#ifndef NET_MOCK_H
#define NET_MOCK_H
#include <stddef.h>
#include <stdint.h>
#include <net/skb.h>
extern struct net_interface mock_iface;
extern struct netdev mock_netdev;
struct sk_buff *mock_skb_from_frame(const uint8_t *frame, size_t n);
#endif
