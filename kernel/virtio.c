/* virtio.c - legacy virtio-mmio transport (version 1, QEMU virt).
 *
 * Slots live at 0x10001000 + n*0x1000 (see DTB virtio_mmio@...).
 * Legacy queue layout: desc table, then avail ring, then used ring
 * aligned up to 4096 (QEMU virtio_queue_update_rings).  Addresses are
 * physical == virtual (identity map), so static buffers work directly.
 */
#include "miniOS.h"
#include "virtio.h"
#include "mini_net.h"
#include <string.h>

#define MMIO_MAGIC_OFF     0x000
#define MMIO_VERSION_OFF   0x004
#define MMIO_DEVICE_ID_OFF 0x008
#define MMIO_VENDOR_OFF    0x00c
#define MMIO_QUEUE_SEL     0x030
#define MMIO_QUEUE_NUM_MAX 0x034
#define MMIO_QUEUE_NUM     0x038
#define MMIO_QUEUE_ALIGN   0x03c
#define MMIO_QUEUE_PFN    0x040
#define MMIO_QUEUE_NOTIFY  0x050
#define MMIO_STATUS       0x070
#define MMIO_GUEST_PAGE   0x028

#define STATUS_ACK   1
#define STATUS_DRIV  2
#define STATUS_OK    4

#define VRING_DESC_F_WRITE 2

static inline volatile uint32_t *mmio_reg(volatile uint32_t *base, uint32_t off)
{ return (volatile uint32_t *)((uintptr_t)base + off); }

void virtio_mmio_write(volatile uint32_t *base, uint32_t off, uint32_t v)
{ *mmio_reg(base, off) = v; }
uint32_t virtio_mmio_read(volatile uint32_t *base, uint32_t off)
{ return *mmio_reg(base, off); }

volatile uint32_t *virtio_find(uint32_t device_id)
{
    for (volatile uint32_t *base = (volatile uint32_t *)0x10001000UL;
         base <= (volatile uint32_t *)0x10008000UL;
         base = (volatile uint32_t *)((uintptr_t)base + 0x1000)) {
        if (virtio_mmio_read(base, MMIO_MAGIC_OFF) != VIRTIO_MMIO_MAGIC) continue;
        if (virtio_mmio_read(base, MMIO_VERSION_OFF) != 1) continue; /* legacy */
        if (virtio_mmio_read(base, MMIO_DEVICE_ID_OFF) == device_id)
            return base;
    }
    return 0;
}

void virtio_status(volatile uint32_t *base, uint32_t v)
{ virtio_mmio_write(base, MMIO_STATUS, v); }
void virtio_status_set(volatile uint32_t *base, uint32_t mask)
{ virtio_mmio_write(base, MMIO_STATUS, virtio_mmio_read(base, MMIO_STATUS) | mask); }

static uint32_t align_up(uint32_t v, uint32_t a) { return (v + a - 1) & ~(a - 1); }

int vring_setup(volatile uint32_t *base, int qidx, int num, uint8_t *mem, vring_t *vq)
{
    virtio_mmio_write(base, MMIO_QUEUE_SEL, (uint32_t)qidx);
    uint32_t maxq = virtio_mmio_read(base, MMIO_QUEUE_NUM_MAX);
    if (maxq == 0) return -1;
    if ((uint32_t)num > maxq) num = (int)maxq;
    memset(mem, 0, (size_t)align_up((uint32_t)(num * 16 + 4 + num * 2), 4096) + 4 + (uint32_t)num * 8 + 16);
    /* Order matters: QEMU's virtio_queue_update_rings runs on QUEUE_NUM
     * write and only acts if align and desc addr are already set. */
    virtio_mmio_write(base, MMIO_QUEUE_ALIGN, 4096);
    virtio_mmio_write(base, MMIO_QUEUE_PFN, (uint32_t)((uintptr_t)mem >> 12));
    virtio_mmio_write(base, MMIO_QUEUE_NUM, (uint32_t)num);
    vq->num = (uint32_t)num;
    vq->desc = (void *)mem;
    vq->avail = (void *)(mem + num * 16);
    vq->used = (void *)((uintptr_t)mem + align_up((uint32_t)(num * 16 + 4 + num * 2), 4096));
    vq->last_used_idx = 0;
    return 0;
}

void vring_notify(volatile uint32_t *base, int qidx)
{ virtio_mmio_write(base, MMIO_QUEUE_NOTIFY, (uint32_t)qidx); }

void vring_push(vring_t *vq, uint16_t desc_idx)
{
    uint16_t idx = vq->avail->idx;
    vq->avail->ring[idx % vq->num] = desc_idx;
    vq->avail->idx = idx + 1;
}

static int wait_used(vring_t *vq, uint16_t want_id, uint32_t *len_out)
{
    for (long i = 0; i < 10000000L; i++) {
        if (vq->used->idx != vq->last_used_idx) {
            uint16_t idx = vq->last_used_idx;
            uint32_t id = vq->used->ring[idx % vq->num].id;
            uint32_t len = vq->used->ring[idx % vq->num].len;
            vq->last_used_idx = vq->used->idx;
            if (id == want_id) { if (len_out) *len_out = len; return 0; }
            /* unexpected entry: keep polling */
        }
    }
    puts("[vring] timeout used_idx="); putdec(vq->used->idx);
    puts(" last="); putdec(vq->last_used_idx);
    puts(" avail_idx="); putdec(vq->avail->idx);
    puts(" desc0.addr="); puthex(vq->desc[0].addr, 8);
    puts(" desc0.len="); putdec(vq->desc[0].len);
    puts(" desc0.flags="); putdec(vq->desc[0].flags); puts("\n");
    return -1;
}

void virtio_init_all(void)
{
    virtio_blk_init();
    virtio_net_init();
}

int vring_send_sync(volatile uint32_t *base, int qidx, vring_t *vq,
                    void *out, uint32_t out_len, void *resp, uint32_t resp_len)
{
    /* desc 0: out; desc 1: in (if resp). Reused every call. */
    vq->desc[0].addr = (uint64_t)(uintptr_t)out;
    vq->desc[0].len = out_len;
    vq->desc[0].flags = 0;
    vq->desc[0].next = 0;
    if (resp) {
        vq->desc[0].flags = 1; /* NEXT */
        vq->desc[0].next = 1;
        vq->desc[1].addr = (uint64_t)(uintptr_t)resp;
        vq->desc[1].len = resp_len;
        vq->desc[1].flags = VRING_DESC_F_WRITE;
        vq->desc[1].next = 0;
    }
    vring_push(vq, 0);
    vring_notify(base, qidx);
    return wait_used(vq, 0, 0);
}
