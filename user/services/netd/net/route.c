#include "route.h"
#include <net/nettypes.h>
#include <string.h>
#include <util/log.h>

/** @brief Routes sorted by prefix_len descending, then metric ascending. */
static Route route_table[ROUTE_MAX];
/** @brief Number of entries in route_table. */
static size_t route_count;

/** @brief Whether @p a belongs before @p b in lookup order. */
static bool RouteBefore(const Route *a, const Route *b)
{
    if (a->prefix_len != b->prefix_len)
        return a->prefix_len > b->prefix_len;
    return a->metric < b->metric;
}

/** @brief Removes entry @p i and closes the gap. */
static void RouteRemoveAt(size_t i)
{
    memmove(&route_table[i], &route_table[i + 1], (route_count - i - 1) * sizeof(Route));
    route_count--;
}

const Route *RouteDefault(const NetInterface *nif)
{
    for (size_t i = 0; i < route_count; i++) {
        const Route *r = &route_table[i];
        if (r->prefix_len == 0 && (!nif || r->nif == nif))
            return r;
    }
    return NULL;
}

Ipv4Addr RouteGateway(const NetInterface *nif)
{
    const Route *r = RouteDefault(nif);
    return r ? r->gateway : 0;
}

/** @brief Inserts @p r at its sorted position; the table must have room. */
static const Route *RouteInsert(const Route *r)
{
    size_t i = 0;
    while (i < route_count && !RouteBefore(r, &route_table[i]))
        i++;
    memmove(&route_table[i + 1], &route_table[i], (route_count - i) * sizeof(Route));
    route_table[i] = *r;
    route_count++;
    return &route_table[i];
}

const Route *RouteAdd(Ipv4Addr dst, uint8_t prefix_len, Ipv4Addr gateway, NetInterface *nif,
                      uint16_t metric, uint8_t origin)
{
    if (!nif || prefix_len > 32)
        return NULL;
    Route r = {
        .dst = dst & Ipv4PrefixMask(prefix_len),
        .prefix_len = prefix_len,
        .gateway = gateway,
        .nif = nif,
        .metric = metric,
        .origin = origin,
    };
    for (size_t i = 0; i < route_count; i++) {
        Route *e = &route_table[i];
        if (e->dst == r.dst && e->prefix_len == prefix_len && e->nif == nif &&
            e->origin == origin) {
            RouteRemoveAt(i);
            break;
        }
    }
    if (route_count == ROUTE_MAX)
        return NULL;
    return RouteInsert(&r);
}

size_t RouteDel(Ipv4Addr dst, uint8_t prefix_len, uint8_t origin)
{
    if (prefix_len > 32)
        return 0;
    dst &= Ipv4PrefixMask(prefix_len);
    size_t removed = 0;
    for (size_t i = 0; i < route_count;) {
        const Route *r = &route_table[i];
        if (r->dst == dst && r->prefix_len == prefix_len && r->origin == origin) {
            RouteRemoveAt(i);
            removed++;
        } else {
            i++;
        }
    }
    return removed;
}

void RouteFlush(const NetInterface *nif, uint8_t origin)
{
    for (size_t i = 0; i < route_count;) {
        if (route_table[i].nif == nif && route_table[i].origin == origin)
            RouteRemoveAt(i);
        else
            i++;
    }
}

const Route *RouteAt(size_t i)
{
    return (i < route_count) ? &route_table[i] : NULL;
}

const Route *RouteLookup(Ipv4Addr dst)
{
    for (size_t i = 0; i < route_count; i++) {
        const Route *r = &route_table[i];
        if ((dst ^ r->dst) & Ipv4PrefixMask(r->prefix_len))
            continue;
        if (r->nif != &netif_lo && (!NetifAttached(r->nif) || !r->nif->link_up))
            continue;
        return r;
    }
    return NULL;
}

void RouteDump(void)
{
    for (size_t i = 0; i < route_count; i++) {
        const Route *r = &route_table[i];
        LOG_INFO(LOG_TAG, "route %u.%u.%u.%u/%u via %u.%u.%u.%u dev %s metric %u origin %u",
                 IP4(r->dst), (unsigned)r->prefix_len, IP4(r->gateway), r->nif->name,
                 (unsigned)r->metric, (unsigned)r->origin);
    }
}

void RouteSetConnected(NetInterface *nif)
{
    RouteFlush(nif, ROUTE_CONNECTED);
    if (nif->ip)
        RouteAdd(nif->ip, __builtin_popcount(nif->netmask), 0, nif, 0, ROUTE_CONNECTED);
}

int TxFrameRoute(TxFrame *f, Ipv4Addr dst, uint16_t headroom)
{
    if (Ipv4IsLoopback(dst) || NetifByIp(dst)) {
        int rc = TxFrameInit(f, &netif_lo, headroom);
        f->next_hop = dst;
        return rc;
    }

    const Route *r = RouteLookup(dst);
    if (!r)
        return ERR_NOENT;
    int rc = TxFrameInit(f, r->nif, headroom);
    if (rc != ZUZU_OK)
        return rc;
    f->next_hop = (r->gateway && dst != BROADCAST_IP) ? r->gateway : dst;
    return ZUZU_OK;
}
