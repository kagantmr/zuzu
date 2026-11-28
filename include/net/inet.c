/**
 * @file inet.c
 * 
 * @brief Implementation of IP conversion functions.
 */

#include "nettypes.h"
#include <stdbool.h>
#include <string.h>

bool Ipv4ToBytes(const char *s, Ipv4Addr *out)
{
    uint32_t addr = 0;
    for (int i = 0; i < 4; i++) {
        uint32_t v = 0;
        int digits = 0;
        for (; *s >= '0' && *s <= '9'; s++, digits++) {
            v = (v * 10) + (uint32_t)(*s - '0');
            if (v > 255)
                return false;
        }
        if (digits == 0 || digits > 3 || *s != (i == 3 ? '\0' : '.'))
            return false;
        addr |= v << (8 * i);
        if (i < 3)
            s++;
    }
    *out = addr;
    return true;
}

Ipv4Addr Ipv4PrefixMask(uint32_t prefix_len)
{
    uint32_t mask = 0;
    for (uint32_t i = 0; i < 4 && prefix_len > 8 * i; i++) {
        uint32_t bits = prefix_len - 8 * i >= 8 ? 8 : prefix_len - 8 * i;
        mask |= ((0xFFu << (8 - bits)) & 0xFFu) << (8 * i);
    }
    return mask;
}

bool Ipv4ParseCidr(const char *s, Ipv4Addr *ip, uint32_t *prefix_len)
{
    const char *slash = strchr(s, '/');
    if (!slash)
        return false;
    char buf[16];
    size_t n = (size_t)(slash - s);
    if (n == 0 || n >= sizeof(buf))
        return false;
    memcpy(buf, s, n);
    buf[n] = '\0';

    uint32_t prefix = 0;
    const char *p = slash + 1;
    if (!*p)
        return false;
    for (; *p; p++) {
        if (*p < '0' || *p > '9' || (prefix = prefix * 10 + (uint32_t)(*p - '0')) > 32)
            return false;
    }
    if (!Ipv4ToBytes(buf, ip))
        return false;
    *prefix_len = prefix;
    return true;
}

void Ipv4ToStr(Ipv4Addr ip, char *buf) { (void)snprintf(buf, 16, "%u.%u.%u.%u", IP4(ip)); }
