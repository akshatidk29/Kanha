#include "drivers/ata.h"
#include "drivers/blockDevice.h"

#define SECTORS_PER_BLOCK (BLOCK_DEVICE_BLOCK_SIZE / ATA_SECTOR_SIZE)

static struct BlockDevice blockDevices[2];

static int ataReadBlock(const struct BlockDevice *device, uint32_t block, uint8_t *buffer) {
    return ataRead(device->id, block * SECTORS_PER_BLOCK, SECTORS_PER_BLOCK, buffer);
}

static int ataWriteBlock(const struct BlockDevice *device, uint32_t block, const uint8_t *buffer) {
    return ataWrite(device->id, block * SECTORS_PER_BLOCK, SECTORS_PER_BLOCK, buffer);
}

const struct BlockDevice *ataBlockDevice(uint8_t drive) {
    const struct AtaDevice *ata = ataGetDevice(drive);
    if (!ata)
        return NULL;

    struct BlockDevice *device = &blockDevices[drive];
    device->id = drive;
    device->blockCount = ata->sectorCount / SECTORS_PER_BLOCK;
    device->read = ataReadBlock;
    device->write = ataWriteBlock;
    return device;
}
