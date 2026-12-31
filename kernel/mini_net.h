#pragma once
#include <stdint.h>

struct netif;
struct pbuf;

/* Polled IPv4 network stack.  All entry points run in kernel context. */
int  mini_net_init(void);
int  mini_net_present(void);
void mini_net_poll(void);
void mini_net_get_config(uint8_t *ip, uint8_t *mask, uint8_t *gw,
                         uint8_t *dns, uint8_t *mac);
struct netif *mini_net_default(void);
int  mini_net_resolve(const char *name, uint32_t *addr);

/* virtio-net driver entry points used by the lwIP netif. */
int  virtio_net_init(void);
int  virtio_net_present(void);
void virtio_net_get_mac(uint8_t mac[6]);
void virtio_net_poll(struct netif *netif);
int  virtio_net_send(const void *data, uint32_t len);
int  virtio_net_linkoutput(struct netif *netif, struct pbuf *p);
