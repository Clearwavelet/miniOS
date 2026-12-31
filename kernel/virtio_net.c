/* virtio_net.c - legacy virtio-net (device id 1) over virtio-mmio.
 *
 * RX descriptors are pre-armed with writable packet buffers.  TX uses one
 * descriptor and a copied packet so lwIP can release its pbuf chain as soon
 * as linkoutput returns.  Both queues are polled; there are no interrupts.
 */
#include "miniOS.h"
#include "virtio.h"
#include "mini_net.h"
#include <lwip/pbuf.h>
#include <lwip/netif.h>
#include <string.h>

#define NET_DEVICE_ID       1
#define NET_VQ_NUM          128
#define NET_VQ_MEM_SIZE     16384
#define NET_PACKET_SIZE     2048
#define NET_HDR_LEN         10       /* legacy virtio_net_hdr, no offload */
#define NET_TX_QUEUE        1
#define NET_RX_QUEUE        0
#define VRING_DESC_F_WRITE  2

static volatile uint32_t *net_base;
static vring_t net_rx_vq;
static vring_t net_tx_vq;
static uint8_t __attribute__((aligned(4096))) net_rx_vq_mem[NET_VQ_MEM_SIZE];
static uint8_t __attribute__((aligned(4096))) net_tx_vq_mem[NET_VQ_MEM_SIZE];
static uint8_t __attribute__((aligned(8))) net_rx_buf[NET_VQ_NUM][NET_PACKET_SIZE];
static uint8_t __attribute__((aligned(8))) net_tx_buf[NET_PACKET_SIZE];
static int net_present_flag;
static int net_tx_busy;
static uint8_t net_mac[6];

int virtio_net_present(void) { return net_present_flag; }

void virtio_net_get_mac(uint8_t mac[6])
{
    for (int i = 0; i < 6; i++) mac[i] = net_mac[i];
}

static void net_tx_reap(void)
{
    if (!net_tx_busy) return;
    vring_t *vq = &net_tx_vq;
    while (vq->used->idx != vq->last_used_idx) {
        vq->last_used_idx++;
        /* The only TX request uses descriptor zero. */
        net_tx_busy = 0;
    }
}

static int net_tx_wait_free(void)
{
    net_tx_reap();
    if (!net_tx_busy) return 0;
    /* A missing/broken device must not hang the whole kernel. */
    for (long i = 0; i < 10000000L && net_tx_busy; i++)
        net_tx_reap();
    return net_tx_busy ? -1 : 0;
}

/* net_tx_buf contains a zeroed virtio_net_hdr followed by the Ethernet
 * frame.  Legacy QEMU expects this ten-byte header on both TX and RX. */
static int net_tx_submit(uint32_t len)
{
    net_tx_vq.desc[0].addr = (uint64_t)(uintptr_t)net_tx_buf;
    net_tx_vq.desc[0].len = len + NET_HDR_LEN;
    net_tx_vq.desc[0].flags = 0;
    net_tx_vq.desc[0].next = 0;
    net_tx_busy = 1;
    vring_push(&net_tx_vq, 0);
    vring_notify(net_base, NET_TX_QUEUE);
    return 0;
}

static void net_rx_rearm(uint16_t id)
{
    if (id >= net_rx_vq.num) return;
    net_rx_vq.desc[id].addr = (uint64_t)(uintptr_t)net_rx_buf[id];
    net_rx_vq.desc[id].len = NET_PACKET_SIZE;
    net_rx_vq.desc[id].flags = VRING_DESC_F_WRITE;
    net_rx_vq.desc[id].next = 0;
    vring_push(&net_rx_vq, id);
}

void virtio_net_poll(struct netif *netif)
{
    if (!net_present_flag) return;
    net_tx_reap();
    vring_t *vq = &net_rx_vq;
    while (vq->used->idx != vq->last_used_idx) {
        uint16_t old = vq->last_used_idx;
        uint32_t id = vq->used->ring[old % vq->num].id;
        uint32_t len = vq->used->ring[old % vq->num].len;
        vq->last_used_idx = (uint16_t)(old + 1);
        if (id >= vq->num) continue;
        if (len > NET_PACKET_SIZE) len = NET_PACKET_SIZE;
        struct pbuf *p = NULL;
        if (len <= NET_HDR_LEN) len = 0;
        else len -= NET_HDR_LEN;       /* strip virtio_net_hdr */
        if (netif && netif->input && len != 0) {
            p = pbuf_alloc(PBUF_RAW, (u16_t)len, PBUF_RAM);
            if (p) memcpy(p->payload, net_rx_buf[id] + NET_HDR_LEN, len);
        }
        /* Copy before returning the descriptor to the device. */
        net_rx_rearm((uint16_t)id);
        vring_notify(net_base, NET_RX_QUEUE);
        if (p) netif->input(p, netif);
    }
}

int virtio_net_send(const void *data, uint32_t len)
{
    if (!net_present_flag || !data || len == 0 ||
        len > NET_PACKET_SIZE - NET_HDR_LEN)
        return -1;
    if (net_tx_wait_free() != 0) return -1;
    memset(net_tx_buf, 0, NET_HDR_LEN);
    memcpy(net_tx_buf + NET_HDR_LEN, data, len);
    return net_tx_submit(len);
}

int virtio_net_linkoutput(struct netif *netif, struct pbuf *p)
{
    (void)netif;
    if (!net_present_flag || !p || p->tot_len == 0 ||
        p->tot_len > NET_PACKET_SIZE - NET_HDR_LEN)
        return -1;
    if (net_tx_wait_free() != 0) return -1;
    memset(net_tx_buf, 0, NET_HDR_LEN);
    if (pbuf_copy_partial(p, net_tx_buf + NET_HDR_LEN, p->tot_len, 0) != p->tot_len)
        return -1;
    return net_tx_submit(p->tot_len);
}

int virtio_net_init(void)
{
    net_present_flag = 0;
    net_tx_busy = 0;
    net_base = virtio_find(NET_DEVICE_ID);
    if (!net_base) return -1;
    virtio_status(net_base, 0);
    virtio_status_set(net_base, 1 | 2); /* ACK | DRIVER */
    virtio_mmio_write(net_base, 0x028, 4096);
    if (vring_setup(net_base, NET_RX_QUEUE, NET_VQ_NUM,
                    net_rx_vq_mem, &net_rx_vq) != 0 ||
        vring_setup(net_base, NET_TX_QUEUE, 1,
                    net_tx_vq_mem, &net_tx_vq) != 0)
        return -1;

    const volatile uint8_t *cfg = (const volatile uint8_t *)((uintptr_t)net_base + 0x100);
    for (int i = 0; i < 6; i++) net_mac[i] = cfg[i];
    for (uint32_t i = 0; i < net_rx_vq.num; i++) net_rx_rearm((uint16_t)i);
    virtio_status_set(net_base, 4); /* DRIVER_OK */
    /* Announce the pre-armed receive descriptors only after DRIVER_OK.
     * QEMU can ignore queue notifications while the device is still being
     * initialized; without this second notification its RX avail index
     * remains zero even though the guest ring contains all descriptors. */
    vring_notify(net_base, NET_RX_QUEUE);
    net_present_flag = 1;
#if MINIOS_TRACE
    puts("[net] virtio-net ready mac=");
    for (int i = 0; i < 6; i++) puthex(net_mac[i], 2);
    puts("\n");
#endif
    return 0;
}
