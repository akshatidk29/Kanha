#include "fs/ramfs.h"
#include "core/trace.h"
#include "lib/string.h"
#include "mm/heap.h"
#include "task/lock.h"

#define RAMFS_CHUNK_SIZE 1024u
#define RAMFS_FILE_LIMIT (12u * RAMFS_CHUNK_SIZE)
#define RAMFS_DATA_LIMIT (128u * RAMFS_CHUNK_SIZE)
#define RAMFS_NODE_LIMIT 128u

struct RamFs;

struct RamFsNode {
    struct VfsNode node;
    struct RamFs *fs;
    uint8_t *data;
    size_t capacity;
};

struct RamFs {
    struct RamFsNode root;
    struct SpinLock lock;
    uint32_t numNodes;
    size_t allocated;
};

static const struct VfsOps ramfsOps;

static void ramfsSetNode(struct RamFsNode *entry, struct RamFs *fs, const char *name, enum Type type) {
    memset(entry, 0, sizeof(*entry));
    strcpy(entry->node.name, name);
    entry->node.type = type;
    entry->node.ops = &ramfsOps;
    entry->node.deviceData = entry;
    entry->fs = fs;
}

static struct VfsNode *ramfsCreate(struct VfsNode *dir, const char *name, enum Type type) {
    struct RamFsNode *parent = dir->deviceData;
    struct RamFs *fs = parent->fs;

    // VFS serializes creation and publishes the new child after initialization.
    if (fs->numNodes >= RAMFS_NODE_LIMIT)
        return NULL;

    struct RamFsNode *child = kMalloc(sizeof(*child));
    if (!child)
        return NULL;

    ramfsSetNode(child, fs, name, type);
    vfsLinkChild(dir, &child->node);
    fs->numNodes++;
    return &child->node;
}

static int ramfsRead(struct VfsNode *node, uint32_t offset, uint8_t *buffer, size_t size) {
    struct RamFsNode *entry = node->deviceData;
    spinLockAcquire(&entry->fs->lock);

    size_t copied = 0;
    if (offset < node->size && size != 0) {
        copied = node->size - offset;
        if (copied > size)
            copied = size;
        memcpy(buffer, entry->data + offset, copied);
    }
    LAB_TRACE("ramfs-read", "offset", offset, "bytes", copied);
    spinLockRelease(&entry->fs->lock);
    return (int)copied;
}

static int ramfsGrow(struct RamFsNode *entry, size_t end) {
    if (end <= entry->capacity)
        return 0;

    struct RamFs *fs = entry->fs;
    size_t capacity = (end + RAMFS_CHUNK_SIZE - 1) & ~(RAMFS_CHUNK_SIZE - 1);
    if (capacity - entry->capacity > RAMFS_DATA_LIMIT - fs->allocated)
        return -1;

    uint8_t *data = kMalloc(capacity);
    if (!data)
        return -1;

    if (entry->data) {
        memcpy(data, entry->data, entry->node.size);
        kFree(entry->data);
    }
    fs->allocated += capacity - entry->capacity;
    entry->data = data;
    entry->capacity = capacity;
    return 0;
}

static int ramfsWrite(struct VfsNode *node, uint32_t offset, uint8_t *buffer, size_t size) {
    if (size == 0)
        return 0;
    if (offset >= RAMFS_FILE_LIMIT || size > RAMFS_FILE_LIMIT - offset)
        return -1;

    struct RamFsNode *entry = node->deviceData;
    struct RamFs *fs = entry->fs;
    size_t end = offset + size;

    spinLockAcquire(&fs->lock);
    if (ramfsGrow(entry, end) != 0) {
        spinLockRelease(&fs->lock);
        return -1;
    }

    if (offset > node->size)
        memset(entry->data + node->size, 0, offset - node->size);
    memcpy(entry->data + offset, buffer, size);
    if (end > node->size)
        node->size = end;

    LAB_TRACE("ramfs-write", "offset", offset, "bytes", size);
    spinLockRelease(&fs->lock);
    return (int)size;
}

static int ramfsTruncate(struct VfsNode *node) {
    struct RamFsNode *entry = node->deviceData;
    spinLockAcquire(&entry->fs->lock);
    if (entry->data)
        kFree(entry->data);
    entry->fs->allocated -= entry->capacity;
    entry->data = NULL;
    entry->capacity = 0;
    node->size = 0;
    spinLockRelease(&entry->fs->lock);
    return 0;
}

static const struct VfsOps ramfsOps = {
    .read = ramfsRead,
    .write = ramfsWrite,
    .create = ramfsCreate,
    .truncate = ramfsTruncate,
};

struct VfsNode *ramfsMount(void) {
    struct RamFs *fs = kMalloc(sizeof(*fs));
    if (!fs)
        return NULL;

    spinLockInit(&fs->lock);
    fs->numNodes = 1;
    fs->allocated = 0;
    ramfsSetNode(&fs->root, fs, "/", DIR);
    return &fs->root.node;
}
