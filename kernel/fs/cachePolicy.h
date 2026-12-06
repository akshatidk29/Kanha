#ifndef KANHA_CACHE_POLICY_H
#define KANHA_CACHE_POLICY_H

#include <stdint.h>

struct Buffer;

struct CachePolicy {
    uint64_t (*stamp)(const struct Buffer *buf);
    uint32_t id;
};

extern const struct CachePolicy cacheLru;
extern const struct CachePolicy cacheFifo;

#endif
