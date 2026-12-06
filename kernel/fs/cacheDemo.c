#include "fs/bcache.h"
#include "core/trace.h"

#define DEMO_FIRST_BLOCK 64u

int bcacheRunDemo(const struct BlockDevice *device) {
    const uint32_t extra[] = {DEMO_FIRST_BLOCK, DEMO_FIRST_BLOCK + BCACHE_NUM_BUFFERS, DEMO_FIRST_BLOCK};
    const uint32_t count = BCACHE_NUM_BUFFERS + sizeof(extra) / sizeof(extra[0]);
    LAB_TRACE("cache-demo-begin", "first", DEMO_FIRST_BLOCK, "slots", BCACHE_NUM_BUFFERS);

    for (uint32_t i = 0; i < count; i++) {
        uint32_t block = i < BCACHE_NUM_BUFFERS ? DEMO_FIRST_BLOCK + i : extra[i - BCACHE_NUM_BUFFERS];
        LAB_TRACE("cache-demo-request", "index", i, "block", block);
        struct Buffer *buf = bcacheGet(device, block);
        if (!buf)
            return -1;
        bcacheRelease(buf);
    }

    LAB_TRACE("cache-demo-end", "requests", count, "drive", device->id);
    return 0;
}
