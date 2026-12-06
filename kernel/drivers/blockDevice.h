#ifndef KANHA_BLOCK_DEVICE_H
#define KANHA_BLOCK_DEVICE_H

#include <stdint.h>

#define BLOCK_DEVICE_BLOCK_SIZE 1024u

struct BlockDevice {
    uint32_t id;
    uint32_t blockCount;
    
    // Transfer one complete logical block
    int (*read)(const struct BlockDevice *device, uint32_t block, uint8_t *buffer);
    int (*write)(const struct BlockDevice *device, uint32_t block, const uint8_t *buffer);
};

#endif
