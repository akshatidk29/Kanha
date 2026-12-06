#include "fs/bcache.h"
#include "fs/cachePolicy.h"

static uint64_t lruStamp(const struct Buffer *buf) {
    return buf->lastAccess;
}

static uint64_t fifoStamp(const struct Buffer *buf) {
    return buf->loadedAt;
}

const struct CachePolicy cacheLru = {
    .stamp = lruStamp,
    .id = 0,
};

const struct CachePolicy cacheFifo = {
    .stamp = fifoStamp,
    .id = 1,
};
