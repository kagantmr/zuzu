/**
 * @file route.h
 *
 * @brief IPv4 route table: longest-prefix match over a fixed, sorted array.
 */

#ifndef NETD_NET_ROUTE_H
#define NETD_NET_ROUTE_H

#include "../common/globals.h"
#include "../common/netif.h"
#include <stddef.h>
#include <stdint.h>

/** @brief Number of route slots. */
#define ROUTE_MAX 32

/** @brief Who installed a route. */
typedef enum {
    ROUTE_CONNECTED, /**< Subnet of an interface address. */
    ROUTE_DHCP,      /**< Learned from a DHCP lease. */
    ROUTE_STATIC,    /**< Added by configuration. */
    ROUTE_LOOPBACK,  /**< 127.0.0.0/8 via lo. */
} RouteOrigin;

/** @brief One route table entry. */
typedef struct {
    Ipv4Addr dst;       /**< Network address, masked to prefix_len. */
    uint8_t prefix_len; /**< Prefix length, 0..32. */
    Ipv4Addr gateway;   /**< Next hop, 0 when the network is on-link. */
    NetInterface *nif;  /**< Interface the route sends through. */
    uint16_t metric;    /**< Preference among equal prefixes; lower wins. */
    uint8_t origin;     /**< RouteOrigin. */
} Route;

/**
 * @brief Adds a route, or updates the one with the same dst, prefix and interface.
 * @param dst Destination network; host bits are masked off.
 * @param prefix_len Prefix length, 0..32.
 * @param gateway Next hop, 0 for on-link.
 * @param nif Interface to send through.
 * @param metric Preference among equal prefixes; lower wins.
 * @param origin RouteOrigin.
 * @return The entry, or NULL if the arguments are invalid or the table is full.
 */
const Route *RouteAdd(Ipv4Addr dst, uint8_t prefix_len, Ipv4Addr gateway, NetInterface *nif,
                      uint16_t metric, uint8_t origin);

/**
 * @brief Removes every route to @p dst / @p prefix_len.
 * @param dst Destination network; host bits are masked off.
 * @param prefix_len Prefix length.
 * @return Number of routes removed.
 */
size_t RouteDel(Ipv4Addr dst, uint8_t prefix_len);

/**
 * @brief Removes every route through @p nif installed by @p origin.
 * @param nif Interface.
 * @param origin RouteOrigin.
 */
void RouteFlush(const NetInterface *nif, uint8_t origin);

/**
 * @brief Route at position @p i in lookup order.
 * @param i Index from 0.
 * @return The entry, or NULL past the end.
 */
const Route *RouteAt(size_t i);

/**
 * @brief Longest-prefix match for @p dst over usable interfaces.
 * @param dst Destination address.
 * @return The best route, or NULL if none matches.
 */
const Route *RouteLookup(Ipv4Addr dst);

/** @brief Logs every route in lookup order. */
void RouteDump(void);

/**
 * @brief Replaces @p nif's connected route with the subnet of its current address.
 * @param nif Interface; with no address its connected route is just removed.
 */
void RouteSetConnected(NetInterface *nif);

#endif
