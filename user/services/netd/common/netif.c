#include "netif.h"
#include "../net/route.h"

NetInterface netifs[NETIF_MAX] = {[0 ... NETIF_MAX - 1].drv.doorbell = -1};

static NicRing lo_ring;
static NicStatsBlock lo_stats;
static NicCntlBlock lo_cntl;

NetInterface netif_lo = {
    .name = "lo",
    .index = NETIF_MAX,
    .link_up = true,
    .flags = NETD_IF_F_LOOPBACK,
    .drv = {.tx_ring = &lo_ring,
            .rx_ring = &lo_ring,
            .stats = &lo_stats,
            .cntl = &lo_cntl,
            .doorbell = -1},
};

void NetifInit(void)
{
    for (uint8_t i = 0; i < NETIF_MAX; i++)
        netifs[i].index = i;
    netif_lo.ip = htonl(LOCALHOST_IP);
    netif_lo.netmask = htonl(LOCALHOST_MASK);
    RouteAdd(htonl(LOCALHOST_IP), 8, 0, &netif_lo, 0, ROUTE_LOOPBACK);
}

NetInterface *NetifDefault(void)
{
    const Route *r = RouteDefault(NULL);
    if (r)
        return r->nif;
    for (int i = 0; i < NETIF_MAX; i++)
        if (NetifAttached(&netifs[i]))
            return &netifs[i];
    return &netifs[0];
}

NetInterface *NetifRoute(Ipv4Addr dst)
{
    if (Ipv4IsLoopback(dst) || NetifByIp(dst))
        return &netif_lo;
    const Route *r = RouteLookup(dst);
    return r ? r->nif : NetifDefault();
}

NetInterface *NetifByIp(Ipv4Addr ip)
{
    if (ip == 0)
        return NULL;
    for (int i = 0; i < NETIF_MAX; i++)
        if (NetifAttached(&netifs[i]) && netifs[i].ip == ip)
            return &netifs[i];
    return NULL;
}
