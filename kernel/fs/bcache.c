#include "fs/bcache.h"
#include "fs/cachePolicy.h"
#include "core/trace.h"
#include "task/lock.h"
#include "lib/kprintf.h"
#include "lib/string.h"

static struct Buffer buffers[BCACHE_NUM_BUFFERS];
static struct SpinLock bcacheLock;
static uint64_t bcacheClock;
static const struct CachePolicy *const policy = &KANHA_CACHE_POLICY;

void bcacheInitialize(void) {
    spinLockInit(&bcacheLock);
    memset(buffers, 0, sizeof(buffers));
    bcacheClock = 0;
    LAB_TRACE("cache-policy", "id", policy->id, "slots", BCACHE_NUM_BUFFERS);
}

static int flushBuffer(struct Buffer *buf) {
    if (!buf->device->write || buf->device->write(buf->device, buf->blockNum, buf->data) != 0)
        return -1;
    buf->dirty = 0;
    return 0;
}

struct Buffer *bcacheGet(const struct BlockDevice *device, uint32_t blockNum) {
    if (!device || !device->read || blockNum >= device->blockCount)
        return NULL;

    spinLockAcquire(&bcacheLock);
    bcacheClock++;

    // Check if the requested block is already in the cache
    for (int i = 0; i < BCACHE_NUM_BUFFERS; i++) {
        if (buffers[i].valid && buffers[i].device == device && buffers[i].blockNum == blockNum) {
            buffers[i].refCount++;
            buffers[i].lastAccess = bcacheClock;
            LAB_TRACE("cache-hit", "drive", device->id, "block", blockNum);
            spinLockRelease(&bcacheLock);
            return &buffers[i];
        }
    }

    LAB_TRACE("cache-miss", "drive", device->id, "block", blockNum);
    struct Buffer *victim = NULL;
    for (int i = 0; i < BCACHE_NUM_BUFFERS; i++) {
        struct Buffer *entry = &buffers[i];
        if (entry->refCount != 0)
            continue;
        if (!entry->valid) {
            victim = entry;
            break;
        }
        if (!victim || policy->stamp(entry) < policy->stamp(victim))
            victim = entry;
    }

    if (!victim) {
        kprintf("BCACHE ERROR: Out of buffers!");
        spinLockRelease(&bcacheLock);
        return NULL;
    }

    struct Buffer *b = victim;

    // If the evicted buffer has unsaved changes, flush it to disk first
    if (b->valid && b->dirty && flushBuffer(b) != 0) {
        spinLockRelease(&bcacheLock);
        return NULL;
    }

    if (b->valid)
        LAB_TRACE("cache-evict", "drive", b->device->id, "block", b->blockNum);

    // Set up new buffer metadata
    b->device = device;
    b->blockNum = blockNum;
    b->valid = 0;
    b->dirty = 0;
    b->refCount = 1;
    b->loadedAt = bcacheClock;
    b->lastAccess = bcacheClock;

    // Read block from the drive
    if (device->read(device, blockNum, b->data) != 0) {
        kprintf("BCACHE ERROR: Read failed for block 0x%x on device 0x%x\n", blockNum, device->id);
        b->refCount = 0;
        spinLockRelease(&bcacheLock);
        return NULL;
    }

    b->valid = 1;
    spinLockRelease(&bcacheLock);
    return b;
}

void bcacheRelease(struct Buffer *buf) {
    if (!buf)
        return;

    spinLockAcquire(&bcacheLock);
    if (buf->refCount > 0)
        buf->refCount--;
    spinLockRelease(&bcacheLock);
}

int bcacheWrite(struct Buffer *buf) {
    if (!buf)
        return -1;

    spinLockAcquire(&bcacheLock);
    buf->dirty = 1;

    // Write-through
    int result = flushBuffer(buf);
    spinLockRelease(&bcacheLock);
    return result;
}

void bcacheSync(void) {
    spinLockAcquire(&bcacheLock);
    for (int i = 0; i < BCACHE_NUM_BUFFERS; i++) {
        if (buffers[i].valid && buffers[i].dirty)
            flushBuffer(&buffers[i]);
    }
    spinLockRelease(&bcacheLock);
}

int bcacheReadBlock(const struct BlockDevice *device, uint32_t blockNum, void *dest) {
    if (!dest)
        return -1;

    struct Buffer *b = bcacheGet(device, blockNum);
    if (!b)
        return -1;

    memcpy(dest, b->data, BLOCK_DEVICE_BLOCK_SIZE);
    bcacheRelease(b);
    return 0;
}

int bcacheWriteBlock(const struct BlockDevice *device, uint32_t blockNum, const void *src) {
    if (!src || !device || !device->write)
        return -1;

    struct Buffer *b = bcacheGet(device, blockNum);
    if (!b)
        return -1;

    memcpy(b->data, src, BLOCK_DEVICE_BLOCK_SIZE);
    int result = bcacheWrite(b);
    bcacheRelease(b);
    return result;
}

