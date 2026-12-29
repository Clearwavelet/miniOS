#pragma once
#include <stdint.h>
#include <stddef.h>

/* Legacy virtio-mmio transport (QEMU virt, version 1). */
#define VIRTIO_MMIO_MAGIC 0x74726976UL

typedef struct {
    uint32_t num;
    volatile struct { uint64_t addr; uint32_t len; uint16_t flags; uint16_t next; } *desc;
    volatile struct { uint16_t flags; uint16_t idx; uint16_t ring[]; } *avail;
    volatile struct { uint16_t flags; uint16_t idx;
        struct { uint32_t id; uint32_t len; } ring[]; } *used;
    uint16_t last_used_idx;
} vring_t;

/* Find a legacy device by id; returns MMIO base or NULL. */
volatile uint32_t *virtio_find(uint32_t device_id);
void virtio_mmio_write(volatile uint32_t *base, uint32_t off, uint32_t v);
uint32_t virtio_mmio_read(volatile uint32_t *base, uint32_t off);
void virtio_status(volatile uint32_t *base, uint32_t v);
void virtio_status_set(volatile uint32_t *base, uint32_t mask);
int vring_setup(volatile uint32_t *base, int qidx, int num, uint8_t *mem, vring_t *vq);
void vring_notify(volatile uint32_t *base, int qidx);
void vring_push(vring_t *vq, uint16_t desc_idx);
/* Synchronous one-shot: desc0 = out buffer, desc1 (if resp) = in buffer. */
int vring_send_sync(volatile uint32_t *base, int qidx, vring_t *vq,
                    void *out, uint32_t out_len, void *resp, uint32_t resp_len);

/* virtio-blk driver */
int virtio_blk_init(void);
int virtio_blk_present(void);
uint32_t virtio_blk_sectors(void);
int virtio_blk_read_sector(uint32_t sector, uint8_t *buf);
int virtio_blk_write_sector(uint32_t sector, const uint8_t *buf);
int virtio_blk_read_sectors(uint32_t sector, int count, uint8_t *buf);
int virtio_blk_write_sectors(uint32_t sector, int count, const uint8_t *buf);
int virtio_blk_read_blocks(uint32_t first_blk, int nblocks, uint8_t *buf);

void virtio_init_all(void);
