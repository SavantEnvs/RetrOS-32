/* Fuzz harness: RetrOS-32 network receive path (net/ethernet.c, ipv4.c, udp.c, icmp.c, arp.c, utils.c).
 * The input is one raw Ethernet frame, as the NIC driver hands it over: it is copied into an skb whose
 * buffer is the kernel's 0x800 bytes (zero-filled, exactly sized so ASan sees reads past it), skb->len is
 * the frame length, and the frame goes through the same parser chain as net_handle_recieve()
 * (kernel/kthreads/networking.c; TCP excluded). The interface MAC and IP are taken from the frame so
 * the "packet is for us" checks pass and the deeper parsers are reachable. */
#include <string.h>
#include <net/arp.h>
#include <net/icmp.h>
#include <net/ipv4.h>
#include <net/udp.h>
#include "net_mock.h"

#define MAX_FRAME 0x800

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < ETHER_HDR_LENGTH || size > MAX_FRAME) return -1;

    memset(&mock_iface, 0, sizeof mock_iface);
    memset(&mock_netdev, 0, sizeof mock_netdev);
    mock_iface.device = &mock_netdev;
    memcpy(mock_netdev.mac, data, 6);                       /* destination MAC: the frame is for us */
    if (size >= ETHER_HDR_LENGTH + 20) memcpy(&mock_iface.ip, data + ETHER_HDR_LENGTH + 16, 4);

    struct sk_buff *skb = mock_skb_from_frame(data, size);
    int freed = 0;

    if (net_ethernet_parse(skb) < 0) goto out;
    switch (skb->hdr.eth->ethertype) {
    case IP:
        if (net_ipv4_parse(skb) < 0) goto out;
        switch (skb->hdr.ip->proto) {
        case UDP:
            if (net_udp_parse(skb) < 0) goto out;
            break;
        case ICMPV4:
            if (net_icmp_parse(skb) < 0) goto out;
            net_icmp_handle(skb);
            skb_free(skb); freed = 1;
            break;
        default: break;
        }
        break;
    case ARP:
        if (arp_parse(skb) < 0) goto out;
        skb_free(skb); freed = 1;
        break;
    default: break;
    }
out:
    if (!freed) skb_free(skb);
    return 0;
}
