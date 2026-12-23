/* Host mocks for the kernel services the packet parsers in net/ use (skb allocation, interface lookup,
 * routing, DHCP address, sockets, transmit). Sockets never match: the parsers under test are the receive
 * path up to the socket layer. */
#include <stdlib.h>
#include <string.h>
#include <net/net.h>
#include <net/skb.h>
#include <net/routing.h>
#include <net/dhcp.h>
#include <net/socket.h>
#include <serial.h>
#include "net_mock.h"

struct netdev current_netdev;
struct net_interface mock_iface;
struct netdev mock_netdev;

static struct sk_buff *new_skb(void) {
    struct sk_buff *skb = calloc(1, sizeof *skb);
    skb->head = calloc(1, 0x800);          /* ALLOCATE_SKB: an exactly 0x800-byte zeroed buffer */
    skb->data = skb->tail = skb->head;
    skb->end = skb->head + 0x800;
    skb->interface = &mock_iface;
    return skb;
}
struct sk_buff *skb_new(void) { return new_skb(); }
void skb_free(struct sk_buff *skb) { if (skb) { free(skb->head); free(skb); } }

struct sk_buff *mock_skb_from_frame(const uint8_t *frame, size_t n) {
    struct sk_buff *skb = new_skb();
    memcpy(skb->head, frame, n);
    skb->len = (int16_t)n;
    return skb;
}

uint32_t route(uint32_t destination) { return destination; }
struct net_interface *net_get_iface(uint32_t ip) { (void)ip; return &mock_iface; }
int net_send_skb(struct sk_buff *skb) { skb_free(skb); return 0; }
int dhcp_get_ip() { return 0x0a000002; }
struct sock *net_socket_find_udp(uint32_t ip, uint16_t port) { (void)ip; (void)port; return NULL; }
void sock_ref(struct sock *s) { (void)s; }
void sock_deref(struct sock *s) { (void)s; }
error_t net_sock_add_data(struct sock *s, struct sk_buff *skb) { (void)s; (void)skb; return -1; }
int32_t serial_printf(char *fmt, ...) { (void)fmt; return 0; } /* kernel serial log: dropped */
