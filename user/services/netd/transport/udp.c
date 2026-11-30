#include "udp.h"
#include "../common/globals.h"
#include "../common/txframe.h"
#include "../link/eth.h"
#include "../net/ip.h"
#include "../net/route.h"
#include <convert.h>
#include "../common/netif.h"
#include <stddef.h>
#include <string.h>

typedef struct {
    NetPort port;
    UdpCallback handler;
} UdpTableEntry;

static UdpTableEntry udp_table[UDP_MAX_TABLE];

/* Checksum over the UDP pseudo-header + the contiguous UDP segment (header and
   payload). For TX the header's checksum field must be 0 on entry; for RX it
   holds the sender's value and a valid segment folds back to 0. */
static uint16_t UdpChecksum(Ipv4Addr src_ip, Ipv4Addr dst_ip, const uint8_t *seg, uint16_t seg_len)
{
    uint8_t pseudo[12];
    memcpy(&pseudo[0], &src_ip, 4);
    memcpy(&pseudo[4], &dst_ip, 4);
    pseudo[8] = 0;
    pseudo[9] = IP_PROTO_UDP;
    pseudo[10] = (uint8_t)(seg_len >> 8);
    pseudo[11] = (uint8_t)(seg_len & 0xFF);

    uint32_t accum = InetCsumPartial(pseudo, sizeof(pseudo), 0);
    accum = InetCsumPartial(seg, seg_len, accum);
    return InetCsumFold(accum);
}

__attribute__((cold)) void UdpInit(void)
{
    for (size_t i = 0; i < UDP_MAX_TABLE; i++) {
        udp_table[i].port = 0;
        udp_table[i].handler = NULL;
    }
}

int UdpBind(NetPort port, UdpCallback handler)
{
    if (!port || !handler) {
        return ERR_NOPERM; // port 0 is reserved
    }
    int first_free = -1;
    for (int i = 0; i < UDP_MAX_TABLE; i++) {
        if (udp_table[i].port == port && udp_table[i].handler)
            return ERR_DUPLICATE;

        if (!udp_table[i].handler && first_free == -1)
            first_free = i;
    }

    if (first_free == -1)
        return ERR_NOMEM;

    udp_table[first_free].port = port;
    udp_table[first_free].handler = handler;
    return ZUZU_OK;
}

void UdpUnbind(NetPort port) {
    for (int i = 0; i < UDP_MAX_TABLE; i++) {
        if (udp_table[i].port == port && udp_table[i].handler) {
            udp_table[i].port = 0;
            udp_table[i].handler = NULL;
        }
    }
}

void UdpRecv(void *data, uint16_t len, Ipv4Addr src_ip, Ipv4Addr dst_ip)
{
    if (len < 8) {
        return;
    }
    UdpHeader *hdr = (UdpHeader *)data;
    uint16_t ulen = ntohs(hdr->length);
    if (ulen < 8 || len < ulen) {
        return;
    }
    if (hdr->checksum != 0) {
        /* A zero checksum means the sender opted out (legal in IPv4); otherwise
           verify it over the pseudo-header + segment and drop on mismatch. */
        if (UdpChecksum(src_ip, dst_ip, (const uint8_t *)data, ulen) != 0) {
            return;
        }
    }
    // demux
    NetPort dport = ntohs(hdr->dst_port);
    for (size_t i = 0; i < UDP_MAX_TABLE; i++) {
        if (udp_table[i].port == dport && udp_table[i].handler) {
            udp_table[i].handler(src_ip, ntohs(hdr->src_port), dport, (uint8_t *)data + 8,
                                 ulen - 8);
            break;
        }
    }
}

/** @brief Copies the payload into @p f, prepends the UDP header and hands it to IpSend. */
static int UdpFinish(TxFrame *f, Ipv4Addr dst_ip, NetPort src_port, NetPort dst_port,
                     const uint8_t *payload, uint16_t payload_len)
{
    if (payload_len) {
        void *dst = TxFrameAppend(f, payload_len);
        if (!dst)
            return ERR_OVERFLOW;
        memcpy(dst, payload, payload_len);
    }

    UdpHeader *hdr = (UdpHeader *)TxFramePrepend(f, sizeof(UdpHeader));
    if (!hdr)
        return ERR_OVERFLOW;

    hdr->src_port = htons(src_port);
    hdr->dst_port = htons(dst_port);
    hdr->length = htons((uint16_t)(sizeof(UdpHeader) + payload_len));
    hdr->checksum = 0; /* must be zero while computing the checksum */

    /* Checksum covers the pseudo-header and the whole contiguous segment. A
       computed value of 0 is transmitted as 0xFFFF so the receiver doesn't
       mistake it for "no checksum" (RFC 768). */
    Ipv4Addr src_ip = NetifSource(f->nif, dst_ip);
    uint16_t cs = htons(UdpChecksum(src_ip, dst_ip, TxFrameData(f), TxFrameLen(f)));
    hdr->checksum = cs ? cs : 0xFFFF;

    return IpSend(f, src_ip, dst_ip, IP_PROTO_UDP);
}

int UdpSend(Ipv4Addr dst_ip, NetPort src_port, NetPort dst_port, const uint8_t *payload,
            uint16_t payload_len)
{
    if (payload_len > UDP_MAX_PAYLOAD)
        return ERR_OVERFLOW;
    TxFrame f;
    int rc = TxFrameRoute(&f, dst_ip, sizeof(EthHdr) + sizeof(IpHeader) + sizeof(UdpHeader));
    if (rc != ZUZU_OK)
        return rc;
    return UdpFinish(&f, dst_ip, src_port, dst_port, payload, payload_len);
}

int UdpSendVia(NetInterface *nif, Ipv4Addr dst_ip, NetPort src_port, NetPort dst_port,
               const uint8_t *payload, uint16_t payload_len)
{
    if (payload_len > UDP_MAX_PAYLOAD)
        return ERR_OVERFLOW;
    TxFrame f;
    int rc = TxFrameInit(&f, nif, sizeof(EthHdr) + sizeof(IpHeader) + sizeof(UdpHeader));
    if (rc != ZUZU_OK)
        return rc;
    const Route *r = RouteLookup(dst_ip);
    f.next_hop = (r && r->nif == nif && r->gateway && dst_ip != BROADCAST_IP) ? r->gateway : dst_ip;
    return UdpFinish(&f, dst_ip, src_port, dst_port, payload, payload_len);
}
