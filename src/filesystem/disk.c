#include "header/driver/disk.h"
#include "header/cpu/portio.h"

// Sealama 0x80 aktif, maka disk masih sibuk
static void ATA_busy_wait() {
    while (in(0x1F7) & ATA_STATUS_BSY);
}

// Menunggi hingga bit 0x08 aktif
static void ATA_DRQ_wait() {
    while (!(in(0x1F7) & ATA_STATUS_RDY));
}

/*
Note:
0x1F0 : data register
0x1F1 : error / features
0x1F2 : Sector Count
0x1F3 : LBA Low --> Bit 0 sampai 7
0x1F4 : LBA Mid --> Bit 8 sampai 15
0x1F5 : LBA High --> Bit 15 sampai 23
0x1F6 : Drive/Head Register --> pilih master/slave + LBA bit 24 - 27
0x1F7 : Command / Status
0x20 : Read Sector
0x30 : Write Sector
*/

// Membaca beberapa block dari disk ke memory
void read_blocks(void *ptr, uint32_t logical_block_address, uint8_t block_count) {
    ATA_busy_wait();
    out(0x1F6, 0xE0 | ((logical_block_address >> 24) & 0xF));
    out(0x1F2, block_count);
    out(0x1F3, (uint8_t) logical_block_address);
    out(0x1F4, (uint8_t) (logical_block_address >> 8));
    out(0x1F5, (uint8_t) (logical_block_address >> 16));
    out(0x1F7, 0x20);

    uint16_t *target = (uint16_t*) ptr;
    for (uint32_t i = 0; i < block_count; i++) {
        ATA_busy_wait();
        ATA_DRQ_wait();
        for (uint32_t j = 0; j < HALF_BLOCK_SIZE; j++)
            target[j] = in16(0x1F0);
        target += HALF_BLOCK_SIZE;
    }
}

void write_blocks(const void *ptr, uint32_t logical_block_address, uint8_t block_count) {
    ATA_busy_wait();
    out(0x1F6, 0xE0 | ((logical_block_address >> 24) & 0xF));
    out(0x1F2, block_count);
    out(0x1F3, (uint8_t) logical_block_address);
    out(0x1F4, (uint8_t) (logical_block_address >> 8));
    out(0x1F5, (uint8_t) (logical_block_address >> 16));
    out(0x1F7, 0x30);

    for (uint32_t i = 0; i < block_count; i++) {
        ATA_busy_wait();
        ATA_DRQ_wait();
        for (uint32_t j = 0; j < HALF_BLOCK_SIZE; j++)
            out16(0x1F0, ((uint16_t*) ptr)[HALF_BLOCK_SIZE*i + j]);
    }
}