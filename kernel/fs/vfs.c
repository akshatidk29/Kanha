#include <stddef.h>
#include <stdint.h>

#include "fs/vfs.h"
#include "core/trace.h"
#include "lib/string.h"
#include "task/lock.h"
#include "task/process.h"

static struct VfsNode *vfsRoot;
static struct SpinLock createLock;

int vfsSetRoot(struct VfsNode *root) {
    if (vfsRoot || !root || root->type != DIR || !root->ops)
        return -1;
    vfsRoot = root;
    spinLockInit(&createLock);
    return 0;
}

// Mounts are installed during boot
int vfsMountAt(struct VfsNode *dir, struct VfsNode *root) {
    if (!dir || dir->type != DIR || dir == vfsRoot || dir->mountedRoot ||
        !root || root == dir || root == vfsRoot || root->type != DIR || !root->ops || root->parent)
        return -1;
    root->parent = dir->parent;
    dir->mountedRoot = root;
    return 0;
}

void vfsLinkChild(struct VfsNode *dir, struct VfsNode *child) {
    struct VfsNode **link = &dir->firstChild;
    while (*link)
        link = &(*link)->nextSibling;
    child->parent = dir;
    *link = child;
    dir->numChild++;
}

int vfsResolvePath(const char *inPath, char *outPath, size_t maxLen) {
    if (!inPath || !outPath || maxLen == 0)
        return -1;

    char resolved[128];
    resolved[0] = '\0';

    if (inPath[0] == '/') {
        strcpy(resolved, "/");
        inPath++;
    } else {
        struct Process *proc = currentProcess();
        if (proc && proc->cwd[0] != '\0') {
            strncpy(resolved, proc->cwd, sizeof(resolved) - 1);
            resolved[sizeof(resolved) - 1] = '\0';
        } else {
            strcpy(resolved, "/");
        }
    }

    const char *p = inPath;
    while (*p != '\0') {
        while (*p == '/')
            p++;
        if (*p == '\0')
            break;

        char token[32];
        size_t tlen = 0;
        while (*p != '/' && *p != '\0' && tlen < sizeof(token) - 1)
            token[tlen++] = *p++;
        if (*p != '/' && *p != '\0')
            return -1;

        token[tlen] = '\0';

        if (strcmp(token, ".") == 0 || strcmp(token, "..") == 0) {
            struct VfsNode *prefix = vfsOpen(resolved);
            if (!prefix || prefix->type != DIR)
                return -1;
        }

        if (strcmp(token, ".") == 0) {
            continue;
        } else if (strcmp(token, "..") == 0) {
            if (strcmp(resolved, "/") != 0) {
                char *lastSlash = NULL;
                for (char *s = resolved; *s != '\0'; s++) {
                    if (*s == '/')
                        lastSlash = s;
                }
                if (lastSlash == resolved) {
                    resolved[1] = '\0';
                } else if (lastSlash) {
                    *lastSlash = '\0';
                }
            }
        } else {
            size_t rlen = strlen(resolved);
            size_t separator = rlen != 1 || resolved[0] != '/';
            if (rlen + separator + tlen >= sizeof(resolved))
                return -1;
            if (separator) {
                resolved[rlen++] = '/';
                resolved[rlen] = '\0';
            }
            strcat(resolved, token);
        }
    }

    if (resolved[0] == '\0') {
        strcpy(resolved, "/");
    }

    if (strlen(resolved) >= maxLen)
        return -1;
    strcpy(outPath, resolved);
    return 0;
}

struct VfsNode* vfsOpen(const char* path){
    
    if(!path || !vfsRoot)
        return NULL;

    char resolvedPath[128];
    if (vfsResolvePath(path, resolvedPath, sizeof(resolvedPath)) != 0)
        return NULL;

    if (strcmp(resolvedPath, "/") == 0)
        return vfsRoot;

    struct VfsNode *currentNode = vfsRoot;
    const char *p = resolvedPath;
    if (*p == '/')
        p++;
    
    char token[32];

    while (*p != '\0') {
        size_t len = 0;
        while (*p != '/' && *p != '\0' && len < sizeof(token) - 1)
            token[len++] = *p++;
        token[len] = '\0';

        currentNode = vfsFindDir(currentNode, token);
        if (!currentNode)
            return NULL;

        if (*p == '/')
            p++;

        if (*p != '\0' && currentNode->type != DIR)
            return NULL;
    }

    return currentNode;
}

struct VfsNode* vfsCreate(const char* path, enum Type type){
    if(!path || !vfsRoot)
        return NULL;

    char resolvedPath[128];
    if (vfsResolvePath(path, resolvedPath, sizeof(resolvedPath)) != 0)
        return NULL;

    if (strcmp(resolvedPath, "/") == 0)
        return type == DIR ? vfsRoot : NULL;

    char parentPath[128];
    const char *lastSlash = NULL;
    for (const char *p = resolvedPath; *p != '\0'; p++) {
        if (*p == '/') 
            lastSlash = p;
    }

    const char *fileName = NULL;
    if (!lastSlash || lastSlash == resolvedPath) {
        strcpy(parentPath, "/");
        fileName = (lastSlash == resolvedPath) ? (lastSlash + 1) : resolvedPath;
    } else {
        size_t dlen = lastSlash - resolvedPath;
        if (dlen > sizeof(parentPath) - 1) 
            dlen = sizeof(parentPath) - 1;
        memcpy(parentPath, resolvedPath, dlen);
        parentPath[dlen] = '\0';
        fileName = lastSlash + 1;
    }

    struct VfsNode *parentDir = vfsOpen(parentPath);
    if (!parentDir || parentDir->type != DIR || !fileName[0])
        return NULL;

    spinLockAcquire(&createLock);
    struct VfsNode *child = vfsFindDir(parentDir, fileName);
    if (!child && parentDir->ops && parentDir->ops->create) {
        child = parentDir->ops->create(parentDir, fileName, type);
        LAB_TRACE("vfs-create", "type", type, "ok", child != NULL);
    }
    spinLockRelease(&createLock);
    return child && child->type == type ? child : NULL;
}

int vfsRead(struct VfsNode* node,  uint32_t offset, uint8_t* buffer, size_t size){
    if(!node || node->type != REGULAR || !node->ops || !node->ops->read)
        return -1;

    LAB_TRACE("vfs-read", "offset", offset, "requested", size);
    return node->ops->read(node, offset, buffer, size);
}

int vfsTruncate(struct VfsNode *node) {
    if (!node || node->type != REGULAR || !node->ops || !node->ops->truncate)
        return -1;
    return node->ops->truncate(node);
}

int vfsWrite(struct VfsNode* node,  uint32_t offset, uint8_t* buffer, size_t size){
    if(!node || node->type != REGULAR || !node->ops || !node->ops->write)
        return -1;

    LAB_TRACE("vfs-write", "offset", offset, "requested", size);
    return node->ops->write(node, offset, buffer, size);
}


struct VfsNode* vfsReadDir(struct VfsNode* dir, uint32_t idx){

    if(!dir || dir->type != DIR)
        return NULL;

    uint32_t i = 0;
    for(struct VfsNode *c = dir->firstChild; c != NULL; c = c->nextSibling, i++){
        if(i == idx)
            return c;
    }
    return NULL;
}

struct VfsNode* vfsFindDir(struct VfsNode* dir, const char* name){
    
    if (!dir || dir->type != DIR)
        return NULL;

    for(struct VfsNode *c = dir->firstChild; c != NULL; c = c->nextSibling){
        if(strcmp(c->name, name) == 0)
            return c->mountedRoot ? c->mountedRoot : c;
    }

    return NULL;
}
