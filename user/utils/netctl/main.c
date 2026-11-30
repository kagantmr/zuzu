#include <net/protocols/netd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zuzu/msg.h>
#include <zuzu/service.h>
#include <zuzu/zuzu.h>

#define USAGE                                                                                      \
    "usage: netctl [-S netd-service] route [add a.b.c.d/n|default [via a.b.c.d] dev ifname\n"     \
    "                                      [metric n] | del a.b.c.d/n|default]\n"

/** @brief Interface names by slot; lo sits at the slot after the last real one. */
static char if_names[8][8];

/** @brief Send the @p len byte request in the message box; copy a reply of @p want bytes to
 * @p out, or return netd's Err. */
static Err NetdCall(Handle netd, uint32_t len, void *out, uint32_t want)
{
    uint32_t got = 0;
    Err rc = CallPort(netd, len, -1, &got, NULL);
    if (rc != ZUZU_OK)
        return rc;
    if (out && got >= want) {
        memcpy(out, GetMessageBox(), want);
        return ZUZU_OK;
    }
    if (got < sizeof(rc))
        return ERR_MALFORMED;
    memcpy(&rc, GetMessageBox(), sizeof(rc));
    return out && rc == ZUZU_OK ? ERR_MALFORMED : rc;
}

/** @brief Fill if_names from netd's interface walk. */
static Err LoadNames(Handle netd)
{
    NetdNetif nif;
    Err rc;
    for (unsigned i = 0;; i = nif.index + 1) {
        NetdGetNetif req = {.op = NETD_GET_NETIF, .index = (uint8_t)i};
        MsgWrite(&req, sizeof(req));
        rc = NetdCall(netd, sizeof(req), &nif, sizeof(nif));
        if (rc != ZUZU_OK)
            break;
        if (nif.index < sizeof(if_names) / sizeof(if_names[0]))
            memcpy(if_names[nif.index], nif.name, sizeof(if_names[0]) - 1);
    }
    return rc == ERR_NOENT ? ZUZU_OK : rc;
}

/** @brief Slot of the interface named @p name, or -1. */
static int IfIndex(const char *name)
{
    for (unsigned i = 0; i < sizeof(if_names) / sizeof(if_names[0]); i++)
        if (if_names[i][0] && !strncmp(if_names[i], name, sizeof(if_names[0])))
            return (int)i;
    return -1;
}

/** @brief Parse "a.b.c.d/n" or "default" into @p dst and @p prefix_len. */
static bool ParseDst(const char *s, Ipv4Addr *dst, uint32_t *prefix_len)
{
    if (!strcmp(s, "default")) {
        *dst = 0;
        *prefix_len = 0;
        return true;
    }
    return Ipv4ParseCidr(s, dst, prefix_len);
}

/** @brief Print the route table in lookup order. */
static Err ListRoutes(Handle netd)
{
    static const char *const origins[] = {"connected", "dhcp", "static", "loopback"};
    NetdRoute r;
    Err rc;
    for (unsigned i = 0;; i++) {
        NetdGetRoute req = {.op = NETD_ROUTE_GET, .index = (uint8_t)i};
        MsgWrite(&req, sizeof(req));
        rc = NetdCall(netd, sizeof(req), &r, sizeof(r));
        if (rc != ZUZU_OK)
            break;
        if (r.prefix_len == 0)
            printf("default");
        else
            printf("%u.%u.%u.%u/%u", IP4(r.dst), r.prefix_len);
        if (r.gateway)
            printf(" via %u.%u.%u.%u", IP4(r.gateway));
        const char *dev = r.ifindex < sizeof(if_names) / sizeof(if_names[0]) && if_names[r.ifindex][0]
                              ? if_names[r.ifindex]
                              : "?";
        printf(" dev %s proto %s metric %u\n", dev,
               r.origin < sizeof(origins) / sizeof(origins[0]) ? origins[r.origin] : "?",
               r.metric);
    }
    return rc == ERR_NOENT ? ZUZU_OK : rc;
}

/** @brief Handle "route add ..." and "route del ..."; argv[0] is "add" or "del". */
static Err ChangeRoute(Handle netd, int argc, char **argv)
{
    bool add = !strcmp(argv[0], "add");
    if ((!add && strcmp(argv[0], "del")) || argc < 2) {
        printf(USAGE);
        return ERR_BADARG;
    }
    NetdRouteReq req = {.op = add ? NETD_ROUTE_ADD : NETD_ROUTE_DEL};
    if (!ParseDst(argv[1], &req.dst, &req.prefix_len)) {
        printf("netctl: bad destination %s\n", argv[1]);
        return ERR_BADARG;
    }
    if (!add && argc != 2) {
        printf(USAGE);
        return ERR_BADARG;
    }

    int ifindex = -1;
    for (int i = 2; add && i < argc; i += 2) {
        if (i + 1 >= argc) {
            printf(USAGE);
            return ERR_BADARG;
        }
        if (!strcmp(argv[i], "via")) {
            if (!Ipv4ToBytes(argv[i + 1], &req.gateway)) {
                printf("netctl: bad gateway %s\n", argv[i + 1]);
                return ERR_BADARG;
            }
        } else if (!strcmp(argv[i], "dev")) {
            if ((ifindex = IfIndex(argv[i + 1])) < 0) {
                printf("netctl: no interface named %s\n", argv[i + 1]);
                return ERR_NOENT;
            }
        } else if (!strcmp(argv[i], "metric")) {
            char *end;
            req.metric = (uint32_t)strtoul(argv[i + 1], &end, 10);
            if (*end) {
                printf("netctl: bad metric %s\n", argv[i + 1]);
                return ERR_BADARG;
            }
        } else {
            printf(USAGE);
            return ERR_BADARG;
        }
    }
    if (add && ifindex < 0) {
        printf(USAGE);
        return ERR_BADARG;
    }
    req.ifindex = add ? (uint8_t)ifindex : 0;

    MsgWrite(&req, sizeof(req));
    Err rc = NetdCall(netd, sizeof(req), NULL, 0);
    if (rc != ZUZU_OK)
        printf("netctl: cannot %s route: %s\n", argv[0], StrToError(rc));
    return rc;
}

int main(int argc, char **argv)
{
    const char *service = "/svc/netd";
    if (argc >= 3 && !strcmp(argv[1], "-S")) {
        service = argv[2];
        argc -= 2;
        argv += 2;
    }
    if (argc < 2 || strcmp(argv[1], "route")) {
        printf(USAGE);
        return ERR_BADARG;
    }
    Handle netd = LookupService(service);
    if (netd < 0) {
        printf("netctl: can't find %s (%d)\n", service, netd);
        return ERR_SYSDOWN;
    }
    Err rc = LoadNames(netd);
    if (rc == ZUZU_OK && argc > 2)
        return ChangeRoute(netd, argc - 2, argv + 2);
    if (rc == ZUZU_OK)
        rc = ListRoutes(netd);
    if (rc != ZUZU_OK)
        printf("netctl: netd call failed: %s\n", StrToError(rc));
    return rc;
}
