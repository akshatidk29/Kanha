#ifndef KANHA_BCACHE_H
#define KANHA_BCACHE_H

#include <stdint.h>
#include <stddef.h>
#include "drivers/blockDevice.h"

#define BCACHE_NUM_BUFFERS 32

struct Buffer {
    uint8_t data[BLOCK_DEVICE_BLOCK_SIZE];
    uint32_t blockNum;               // Block number
    const struct BlockDevice *device;
    uint8_t valid;                   // 1 if buffer holds valid data
    uint8_t dirty;                   // 1 if buffer has been modified
    uint32_t refCount;               // Number of active users
    uint64_t loadedAt;               // Insertion order
    uint64_t lastAccess;             // Most recent lookup
};

void bcacheInitialize(void);

// Get a cached block
struct Buffer *bcacheGet(const struct BlockDevice *device, uint32_t blockNum);

// Releases a reference
void bcacheRelease(struct Buffer *buf);

// Flushes a modified buffer
int bcacheWrite(struct Buffer *buf);

// Flushes all dirty buffers
void bcacheSync(void);

// Reads a block
int bcacheReadBlock(const struct BlockDevice *device, uint32_t blockNum, void *dest);

// Writes a block
int bcacheWriteBlock(const struct BlockDevice *device, uint32_t blockNum, const void *src);

#ifdef KANHA_CACHE_DEMO
int bcacheRunDemo(const struct BlockDevice *device);
#endif

#endif

