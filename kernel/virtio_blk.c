/* virtio_blk.c - virtio-blk (device id 2) over legacy virtio-mmio.
 *
 * Synchronous, single-request driver: one queue, one 3-descriptor
 * request (header, data, status).  Follows the virtio 0.9.5 legacy
 * sequence (reset, ACK, DRIVER, guest page size, queue setup,
 * DRIVER_OK), then reads the sector capacity from the config space.
 * Queue setup order matches kernel/virtio.c: ALIGN, PFN, NUM last.
 */
#include "miniOS.h"
#include "virtio.h"
#include <string.h>

#define BLK_DEVICE_ID   2
#define BLK_T_IN       0
#define BLK_T_OUT      1
#define BLK_SECTOR     512

typedef struct __attribute__((packed)) {
    uint32_t type;
    uint32_t reserved;
    uint64_t sector;
    uint8_t data[BLK_SECTOR];
    uint8_t status;
} blk_req_t;

static volatile uint32_t *blk_base;
static vring_t blk_vq;
static uint8_t __attribute__((aligned(4096))) blk_vq_mem[8192];
static blk_req_t __attribute__((aligned(4096))) blk_req;
static uint32_t blk_sectors;
static int blk_present_flag;
/* Queue has 16 descriptors: header + 14 data + status = 7 blocks max. */
static uint8_t __attribute__((aligned(4096))) blk_stage[14][BLK_SECTOR];

int virtio_blk_present(void) { return blk_present_flag; }
uint32_t virtio_blk_sectors(void) { return blk_sectors; }

static int blk_wait(void)
{
    for (long i = 0; i < 10000000L; i++) {
        if (blk_vq.used->idx != blk_vq.last_used_idx) {
            uint16_t idx = blk_vq.last_used_idx;
            uint32_t id = blk_vq.used->ring[idx % blk_vq.num].id;
            blk_vq.last_used_idx = idx + 1;   /* advance by one, as input fix */
            if (id == 0) return 0;
        }
    }
    return -1;
}

/* One request transfers up to 14 sectors (7 blocks): header + one
   data descriptor per sector + status.  Batching avoids a notify/wait
   round trip per sector, which dominated ELF-load latency. */
static int blk_transfer_multi(uint64_t sector, int count, uint8_t *buf, int is_write)
{
    if (!blk_present_flag || count < 1 || count > 14 ||
        sector + (uint64_t)count > blk_sectors) return -1;
    blk_req.type = is_write ? BLK_T_OUT : BLK_T_IN;
    blk_req.reserved = 0;
    blk_req.sector = sector;
    blk_req.status = 0xFF;
    if (is_write)
        for (int i = 0; i < count; i++)
            memcpy(blk_stage[i], buf + (size_t)i * BLK_SECTOR, BLK_SECTOR);
    vring_t *vq = &blk_vq;
    vq->desc[0].addr = (uint64_t)(uintptr_t)&blk_req;
    vq->desc[0].len = 16;
    vq->desc[0].flags = 1; vq->desc[0].next = 1;
    for (int i = 0; i < count; i++) {
        vq->desc[1 + i].addr = (uint64_t)(uintptr_t)blk_stage[i];
        vq->desc[1 + i].len = BLK_SECTOR;
        vq->desc[1 + i].flags = 1 | (is_write ? 0 : 2);
        vq->desc[1 + i].next = (uint16_t)(2 + i);
    }
    vq->desc[1 + count].addr = (uint64_t)(uintptr_t)&blk_req.status;
    vq->desc[1 + count].len = 1;
    vq->desc[1 + count].flags = 2; vq->desc[1 + count].next = 0;
    vring_push(vq, 0);
    vring_notify(blk_base, 0);
    if (blk_wait() != 0) return -1;
    if (blk_req.status != 0) return -1;
    if (!is_write)
        for (int i = 0; i < count; i++)
            memcpy(buf + (size_t)i * BLK_SECTOR, blk_stage[i], BLK_SECTOR);
    return 0;
}

int virtio_blk_read_sector(uint32_t sector, uint8_t *buf)
{ return blk_transfer_multi(sector, 1, buf, 0); }
int virtio_blk_write_sector(uint32_t sector, const uint8_t *buf)
{ return blk_transfer_multi(sector, 1, (uint8_t *)buf, 1); }
int virtio_blk_read_sectors(uint32_t sector, int count, uint8_t *buf)
{ return blk_transfer_multi(sector, count, buf, 0); }
int virtio_blk_write_sectors(uint32_t sector, int count, const uint8_t *buf)
{ return blk_transfer_multi(sector, count, (uint8_t *)buf, 1); }
/* Read `nblocks` consecutive blocks (each BLK_SIZE = 2 sectors) in one
   request, into buf. */
int virtio_blk_read_blocks(uint32_t first_blk, int nblocks, uint8_t *buf)
{ return blk_transfer_multi((uint64_t)first_blk * 2, nblocks * 2, buf, 0); }

int virtio_blk_init(void)
{
    blk_base = virtio_find(BLK_DEVICE_ID);
#if MINIOS_TRACE
    puts("[blk] find base="); puthex((uintptr_t)blk_base, 16); puts("\n");
#endif
    if (!blk_base) return -1;
    virtio_status(blk_base, 0);                    /* reset */
    virtio_status_set(blk_base, 1 | 2);           /* ACK | DRIVER */
    virtio_mmio_write(blk_base, 0x028, 4096);     /* guest page size */
    if (vring_setup(blk_base, 0, 16, blk_vq_mem, &blk_vq) != 0) {
#if MINIOS_TRACE
        puts("[blk] vring_setup failed\n");
#endif
        return -1;
    }
    virtio_status_set(blk_base, 4);               /* DRIVER_OK */
    blk_sectors = (uint32_t)(*(volatile uint64_t *)((uintptr_t)blk_base + 0x100));
#if MINIOS_TRACE
    puts("[blk] sectors="); putdec(blk_sectors); puts("\n");
#endif
    if (blk_sectors == 0) return -1;
    blk_present_flag = 1;
    return 0;
}
