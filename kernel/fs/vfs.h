#ifndef KANHA_VFS_H
#define KANHA_VFS_H

#include <stddef.h>
#include <stdint.h>

enum Type{
    REGULAR,
    DIR,
};

struct VfsNode;

struct VfsOps {
    int (*read)(struct VfsNode *node, uint32_t offset, uint8_t *buffer, size_t size);
    int (*write)(struct VfsNode *node, uint32_t offset, uint8_t *buffer, size_t size);
    int (*truncate)(struct VfsNode *node);
    struct VfsNode *(*create)(struct VfsNode *dir, const char *name, enum Type type);
};

struct VfsNode {

    char name[32];
    uint32_t size;
    enum Type type;

    struct VfsNode *parent;

    uint32_t numChild;
    struct VfsNode *firstChild;
    struct VfsNode *nextSibling;
    struct VfsNode *mountedRoot;

    const struct VfsOps *ops;
    void *deviceData;
};


int vfsSetRoot(struct VfsNode *root);
int vfsMountAt(struct VfsNode *dir, struct VfsNode *root);
void vfsLinkChild(struct VfsNode *dir, struct VfsNode *child);
int vfsResolvePath(const char *inPath, char *outPath, size_t maxLen);

struct VfsNode* vfsOpen(const char* path);
struct VfsNode* vfsCreate(const char* path, enum Type type);

int vfsRead(struct VfsNode* node,  uint32_t offset, uint8_t* buffer, size_t size);
int vfsTruncate(struct VfsNode *node);
int vfsWrite(struct VfsNode *node, uint32_t offset, uint8_t *buffer, size_t size);

struct VfsNode* vfsReadDir(struct VfsNode* dir, uint32_t idx);
struct VfsNode* vfsFindDir(struct VfsNode* dir, const char* name);

#endif
