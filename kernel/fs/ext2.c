#include "fs/ext2.h"
#include "core/trace.h"
#include "fs/bcache.h"
#include "lib/kprintf.h"
#include "lib/string.h"
#include "mm/heap.h"

static const struct BlockDevice *ext2Device;

static struct Ext2Superblock sb;
static struct Ext2GroupDesc *groupDescs = NULL;

static const uint32_t blockSize = BLOCK_DEVICE_BLOCK_SIZE;
static uint32_t numGroups = 0;

static struct VfsNode ext2RootDir;

static int ext2Read(struct VfsNode *node, uint32_t offset, uint8_t *buffer, size_t size);
static int ext2Write(struct VfsNode *node, uint32_t offset, uint8_t *buffer, size_t size);
static int ext2Truncate(struct VfsNode *node);
static int ext2FreeBlock(uint32_t block);
static int ext2FreeInode(uint32_t inode);
static struct VfsNode *ext2Create(struct VfsNode *dir, const char *name, enum Type type);

static const struct VfsOps ext2Ops = {
    .read = ext2Read,
    .write = ext2Write,
    .create = ext2Create,
    .truncate = ext2Truncate,
};

static int ext2ReadInode(uint32_t inodeNum, struct Ext2Inode *outInode) {
    if (!outInode || inodeNum == 0) 
        return -1;

    uint32_t groupIndex = (inodeNum - 1) / sb.inodesPerGroup;
    uint32_t indexInGroup = (inodeNum - 1) % sb.inodesPerGroup;
    uint32_t inodeSize = sb.inodeSize ? sb.inodeSize : sizeof(struct Ext2Inode);

    if (groupIndex >= numGroups) 
        return -1;

    uint32_t blockNum = groupDescs[groupIndex].inodeTable + (indexInGroup * inodeSize) / blockSize;
    uint32_t offsetInBlock = (indexInGroup * inodeSize) % blockSize;

    struct Buffer *b = bcacheGet(ext2Device, blockNum);
    if (!b) 
        return -1;

    memcpy(outInode, b->data + offsetInBlock, sizeof(struct Ext2Inode));
    bcacheRelease(b);
    return 0;
}

static int ext2WriteInode(uint32_t inodeNum, const struct Ext2Inode *inInode) {
    if (!inInode || inodeNum == 0) 
        return -1;

    uint32_t groupIndex = (inodeNum - 1) / sb.inodesPerGroup;
    uint32_t indexInGroup = (inodeNum - 1) % sb.inodesPerGroup;
    uint32_t inodeSize = sb.inodeSize ? sb.inodeSize : sizeof(struct Ext2Inode);

    if (groupIndex >= numGroups) 
        return -1;

    uint32_t blockNum = groupDescs[groupIndex].inodeTable + (indexInGroup * inodeSize) / blockSize;
    uint32_t offsetInBlock = (indexInGroup * inodeSize) % blockSize;

    struct Buffer *b = bcacheGet(ext2Device, blockNum);
    if (!b)
        return -1;

    memcpy(b->data + offsetInBlock, inInode, sizeof(struct Ext2Inode));
    int result = bcacheWrite(b);
    bcacheRelease(b);
    return result;
}

static int ext2SyncMetadata(void) {
    if (bcacheWriteBlock(ext2Device, 1, &sb) != 0)
        return -1;

    uint32_t descTableBlock = 2;
    size_t descTableBytes = numGroups * sizeof(struct Ext2GroupDesc);
    struct Buffer *gb = bcacheGet(ext2Device, descTableBlock);

    if (!gb)
        return -1;
    memcpy(gb->data, groupDescs, descTableBytes);
    int result = bcacheWrite(gb);
    bcacheRelease(gb);
    return result;
}

static uint32_t ext2AllocBlock(void) {
    for (uint32_t g = 0; g < numGroups; g++) {
        if (groupDescs[g].freeBlocksCount == 0)
            continue;

        struct Buffer *b = bcacheGet(ext2Device, groupDescs[g].blockBitmap);
        if (!b)
            continue;

        for (uint32_t i = 0; i < blockSize; i++) {
            if (b->data[i] != 0xFF) {
                for (uint8_t bit = 0; bit < 8; bit++) {
                    if (!(b->data[i] & (1 << bit))) {
                        b->data[i] |= (1 << bit);
                        int result = bcacheWrite(b);
                        if (result != 0) {
                            b->data[i] &= ~(1u << bit);
                            bcacheWrite(b);
                        }
                        bcacheRelease(b);
                        if (result != 0)
                            return 0;

                        groupDescs[g].freeBlocksCount--;
                        sb.freeBlocksCount--;
                        uint32_t blockNum = g * sb.blocksPerGroup + (i * 8 + bit) + sb.firstDataBlock;
                        struct Buffer *block = NULL;
                        if (ext2SyncMetadata() == 0)
                            block = bcacheGet(ext2Device, blockNum);
                        if (block) {
                            memset(block->data, 0, blockSize);
                            result = bcacheWrite(block);
                            bcacheRelease(block);
                            if (result == 0)
                                return blockNum;
                        }
                        if (ext2FreeBlock(blockNum) == 0)
                            ext2SyncMetadata();
                        return 0;
                    }
                }
            }
        }
        bcacheRelease(b);
    }
    kprintf("EXT2: Out of disk space.\n");
    return 0;
}

static uint32_t ext2AllocInode(void) {
    for (uint32_t g = 0; g < numGroups; g++) {
        if (groupDescs[g].freeInodesCount == 0)
            continue;

        struct Buffer *b = bcacheGet(ext2Device, groupDescs[g].inodeBitmap);
        if (!b)
            continue;

        uint32_t bytesToScan = sb.inodesPerGroup / 8;
        if (bytesToScan > blockSize)
            bytesToScan = blockSize;

        for (uint32_t i = 0; i < bytesToScan; i++) {
            if (b->data[i] != 0xFF) {
                for (uint8_t bit = 0; bit < 8; bit++) {
                    if (!(b->data[i] & (1 << bit))) {
                        b->data[i] |= (1 << bit);
                        int result = bcacheWrite(b);
                        if (result != 0) {
                            b->data[i] &= ~(1u << bit);
                            bcacheWrite(b);
                        }
                        bcacheRelease(b);
                        if (result != 0)
                            return 0;

                        groupDescs[g].freeInodesCount--;
                        sb.freeInodesCount--;
                        uint32_t inodeNum = g * sb.inodesPerGroup + (i * 8 + bit) + 1;
                        if (ext2SyncMetadata() == 0)
                            return inodeNum;
                        if (ext2FreeInode(inodeNum) == 0)
                            ext2SyncMetadata();
                        return 0;
                    }
                }
            }
        }
        bcacheRelease(b);
    }
    kprintf("EXT2: Out of inodes.\n");
    return 0;
}

static int ext2Read(struct VfsNode *node, uint32_t offset, uint8_t *buffer, size_t size) {
    if (!node || !buffer)
        return -1;

    uint32_t inodeNum = (uint32_t)node->deviceData;
    struct Ext2Inode inode;
    if (ext2ReadInode(inodeNum, &inode) != 0)
        return -1;

    if (offset >= inode.size)
        return 0; // End of file

    size_t toRead = size;
    if (toRead > inode.size - offset)
        toRead = inode.size - offset;

    size_t totalRead = 0;
    uint32_t ptrsPerBlock = blockSize / sizeof(uint32_t);

    while (totalRead < toRead) {

        uint32_t currentOffset = offset + totalRead;
        uint32_t fileBlock = currentOffset / blockSize;
        uint32_t blockOffset = currentOffset % blockSize;
        size_t chunk = blockSize - blockOffset;

        if (chunk > toRead - totalRead)
            chunk = toRead - totalRead;

        uint32_t diskBlock = 0;

        if (fileBlock < 12) {
            diskBlock = inode.blockPointers[fileBlock];
        } else if (fileBlock < 12 + ptrsPerBlock) {
            uint32_t indirectBlock = inode.blockPointers[12];
            if (indirectBlock != 0) {
                struct Buffer *ib = bcacheGet(ext2Device, indirectBlock);
                if (!ib)
                    return totalRead ? (int)totalRead : -1;
                uint32_t *table = (uint32_t *)ib->data;
                diskBlock = table[fileBlock - 12];
                bcacheRelease(ib);
            }
        } else {
            return totalRead ? (int)totalRead : -1;
        }

        LAB_TRACE("ext2-read", "inode", inodeNum, "block", diskBlock);
        if (diskBlock == 0) {
            memset(buffer + totalRead, 0, chunk);
        } else {
            struct Buffer *b = bcacheGet(ext2Device, diskBlock);
            if (!b)
                return totalRead ? (int)totalRead : -1;
            memcpy(buffer + totalRead, b->data + blockOffset, chunk);
            bcacheRelease(b);
        }

        totalRead += chunk;
    }

    return (int)totalRead;
}

static int ext2Write(struct VfsNode *node, uint32_t offset, uint8_t *buffer, size_t size) {
    if (!node || !buffer || size == 0)
        return 0;

    uint32_t inodeNum = (uint32_t)node->deviceData;
    struct Ext2Inode inode;
    if (ext2ReadInode(inodeNum, &inode) != 0)
        return -1;

    size_t totalWritten = 0;
    while (totalWritten < size) {
        uint32_t currentOffset = offset + totalWritten;
        uint32_t fileBlock = currentOffset / blockSize;
        uint32_t blockOffset = currentOffset % blockSize;
        size_t chunk = blockSize - blockOffset;
        if (chunk > size - totalWritten)
            chunk = size - totalWritten;

        if (fileBlock >= 12)
            break;

        uint32_t diskBlock = inode.blockPointers[fileBlock];
        int isNew = diskBlock == 0;
        if (isNew && !(diskBlock = ext2AllocBlock()))
            break;

        LAB_TRACE("ext2-write", "inode", inodeNum, "block", diskBlock);
        struct Buffer *b = bcacheGet(ext2Device, diskBlock);
        if (!b)
            break;

        memcpy(b->data + blockOffset, buffer + totalWritten, chunk);
        int result = bcacheWrite(b);
        bcacheRelease(b);
        if (result != 0)
            break;

        if (isNew) {
            inode.blockPointers[fileBlock] = diskBlock;
            inode.blocks += blockSize / 512;
        }
        totalWritten += chunk;
    }

    if (totalWritten == 0)
        return -1;
    if (offset + totalWritten > inode.size)
        inode.size = offset + totalWritten;
    if (ext2WriteInode(inodeNum, &inode) != 0)
        return -1;
    node->size = inode.size;
    return (int)totalWritten;
}

static int ext2FreeBlock(uint32_t block) {
    if (block < sb.firstDataBlock || block >= sb.blocksCount)
        return -1;
    uint32_t index = block - sb.firstDataBlock;
    uint32_t group = index / sb.blocksPerGroup;
    uint32_t bit = index % sb.blocksPerGroup;
    if (group >= numGroups || bit >= blockSize * 8)
        return -1;
    struct Buffer *bitmap = bcacheGet(ext2Device, groupDescs[group].blockBitmap);
    if (!bitmap)
        return -1;
    uint8_t mask = 1u << (bit % 8);
    if (!(bitmap->data[bit / 8] & mask)) {
        bcacheRelease(bitmap);
        return -1;
    }
    bitmap->data[bit / 8] &= ~mask;
    int result = bcacheWrite(bitmap);
    if (result != 0) {
        bitmap->data[bit / 8] |= mask;
        bcacheWrite(bitmap);
    }
    bcacheRelease(bitmap);
    if (result == 0) {
        groupDescs[group].freeBlocksCount++;
        sb.freeBlocksCount++;
    }
    return result;
}

static int ext2Truncate(struct VfsNode *node) {
    uint32_t ino = (uint32_t)node->deviceData;
    struct Ext2Inode inode;
    if (ext2ReadInode(ino, &inode) != 0 ||
        inode.blockPointers[12] || inode.blockPointers[13] || inode.blockPointers[14])
        return -1;
    if (!inode.size && !inode.blocks)
        return 0;

    uint32_t blocks[12];
    memcpy(blocks, inode.blockPointers, sizeof(blocks));
    memset(inode.blockPointers, 0, sizeof(inode.blockPointers));
    inode.size = 0;
    inode.blocks = 0;
    if (ext2WriteInode(ino, &inode) != 0)
        return -1;
    node->size = 0;

    int result = 0;
    for (size_t i = 0; i < sizeof(blocks) / sizeof(blocks[0]); i++) {
        if (blocks[i] && ext2FreeBlock(blocks[i]) != 0)
            result = -1;
    }
    if (ext2SyncMetadata() != 0)
        result = -1;
    return result;
}

static int ext2FreeInode(uint32_t inode) {
    uint32_t group = (inode - 1) / sb.inodesPerGroup;
    uint32_t bit = (inode - 1) % sb.inodesPerGroup;
    struct Buffer *bitmap = bcacheGet(ext2Device, groupDescs[group].inodeBitmap);
    if (!bitmap)
        return -1;
    uint8_t mask = 1u << (bit % 8);
    bitmap->data[bit / 8] &= ~mask;
    int result = bcacheWrite(bitmap);
    if (result != 0) {
        bitmap->data[bit / 8] |= mask;
        bcacheWrite(bitmap);
    } else {
        groupDescs[group].freeInodesCount++;
        sb.freeInodesCount++;
    }
    bcacheRelease(bitmap);
    return result;
}

static void ext2SetDirEntry(struct Ext2DirEntry *entry, uint32_t inode, uint16_t len,
                            const char *name, size_t nameLen, uint8_t type) {
    entry->inode = inode;
    entry->recLen = len;
    entry->nameLen = nameLen;
    entry->fileType = sb.featureIncompat & EXT2_FEATURE_INCOMPAT_FILETYPE ? type : 0;
    memcpy(entry->name, name, nameLen);
}

static struct Ext2DirEntry *ext2FindDirSpace(struct Buffer *buffer, uint16_t neededLen,
                                            uint16_t *usedLen) {
    for (uint32_t offset = 0; offset + sizeof(struct Ext2DirEntry) <= blockSize;) {
        struct Ext2DirEntry *entry = (struct Ext2DirEntry *)(buffer->data + offset);
        uint16_t actualLen = (sizeof(*entry) + entry->nameLen + 3) & ~3u;
        if (entry->recLen < actualLen || entry->recLen > blockSize - offset ||
            entry->recLen % 4 != 0)
            break;
        if (entry->recLen - actualLen >= neededLen) {
            *usedLen = actualLen;
            return entry;
        }
        offset += entry->recLen;
    }
    return NULL;
}

static int ext2InitializeDirectory(uint32_t block, uint32_t inode, uint32_t parent) {
    struct Buffer *buffer = bcacheGet(ext2Device, block);
    if (!buffer)
        return -1;
    ext2SetDirEntry((struct Ext2DirEntry *)buffer->data, inode, 12, ".", 1, EXT2_FT_DIR);
    ext2SetDirEntry((struct Ext2DirEntry *)(buffer->data + 12), parent, blockSize - 12,
                    "..", 2, EXT2_FT_DIR);
    int result = bcacheWrite(buffer);
    bcacheRelease(buffer);
    return result;
}

static struct VfsNode *ext2Create(struct VfsNode *parentDir, const char *name, enum Type type) {
    uint32_t parentInodeNum = (uint32_t)parentDir->deviceData;
    struct Ext2Inode parentInode;
    if (ext2ReadInode(parentInodeNum, &parentInode) != 0 || !parentInode.blockPointers[0])
        return NULL;

    struct Buffer *parentBlock = bcacheGet(ext2Device, parentInode.blockPointers[0]);
    if (!parentBlock)
        return NULL;

    size_t nameLen = strlen(name);
    uint16_t neededLen = (sizeof(struct Ext2DirEntry) + nameLen + 3) & ~3u;
    uint16_t usedLen;
    struct Ext2DirEntry *entry = ext2FindDirSpace(parentBlock, neededLen, &usedLen);
    if (!entry) {
        kprintf("EXT2: Directory block full\n");
        bcacheRelease(parentBlock);
        return NULL;
    }

    struct VfsNode *child = kMalloc(sizeof(*child));
    if (!child) {
        bcacheRelease(parentBlock);
        return NULL;
    }

    struct Ext2Inode inode = {0};
    uint32_t newInodeNum = ext2AllocInode();
    uint32_t dirBlock = 0;
    int inodeWritten = 0;
    int directoryCounted = 0;
    if (!newInodeNum) {
        bcacheRelease(parentBlock);
        kFree(child);
        return NULL;
    }

    uint32_t group = (newInodeNum - 1) / sb.inodesPerGroup;
    inode.mode = type == DIR ? EXT2_S_IFDIR : EXT2_S_IFREG;
    inode.linksCount = 1;
    if (type == DIR) {
        dirBlock = ext2AllocBlock();
        if (!dirBlock || ext2InitializeDirectory(dirBlock, newInodeNum, parentInodeNum) != 0)
            goto fail;

        inode.blockPointers[0] = dirBlock;
        inode.size = blockSize;
        inode.blocks = blockSize / 512;
        inode.linksCount = 2;
    }

    inodeWritten = 1;
    if (ext2WriteInode(newInodeNum, &inode) != 0)
        goto fail;

    if (type == DIR) {
        directoryCounted = 1;
        groupDescs[group].usedDirsCount++;
        parentInode.linksCount++;
        if (ext2WriteInode(parentInodeNum, &parentInode) != 0 || ext2SyncMetadata() != 0)
            goto fail;
    }

    uint16_t oldLen = entry->recLen;
    entry->recLen = usedLen;
    struct Ext2DirEntry *newEntry = (struct Ext2DirEntry *)((uint8_t *)entry + usedLen);
    uint8_t fileType = type == DIR ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
    ext2SetDirEntry(newEntry, newInodeNum, oldLen - usedLen, name, nameLen, fileType);
    if (bcacheWrite(parentBlock) != 0) {
        entry->recLen = oldLen;
        // Keep the allocation if the directory entry could still be on disk.
        if (bcacheWrite(parentBlock) != 0) {
            bcacheRelease(parentBlock);
            kFree(child);
            return NULL;
        }
        goto fail;
    }
    bcacheRelease(parentBlock);

    memset(child, 0, sizeof(*child));
    strncpy(child->name, name, sizeof(child->name) - 1);
    child->size = inode.size;
    child->type = type;
    child->ops = &ext2Ops;
    child->deviceData = (void *)newInodeNum;
    vfsLinkChild(parentDir, child);
    return child;

fail:
    bcacheRelease(parentBlock);
    kFree(child);
    if (directoryCounted) {
        parentInode.linksCount--;
        ext2WriteInode(parentInodeNum, &parentInode);
        groupDescs[group].usedDirsCount--;
    }
    memset(&inode, 0, sizeof(inode));
    if (!inodeWritten || ext2WriteInode(newInodeNum, &inode) == 0) {
        ext2FreeInode(newInodeNum);
        if (dirBlock)
            ext2FreeBlock(dirBlock);
    }
    ext2SyncMetadata();
    return NULL;
}

static void ext2PopulateDirectory(struct VfsNode *dirNode, uint32_t dirInodeNum) {
    struct Ext2Inode dirInode;
    if (ext2ReadInode(dirInodeNum, &dirInode) != 0)
        return;

    uint8_t *dirData = (uint8_t *)kMalloc(dirInode.size);
    if (!dirData)
        return;

    struct VfsNode tempNode;
    memset(&tempNode, 0, sizeof(tempNode));
    tempNode.deviceData = (void *)dirInodeNum;
    ext2Read(&tempNode, 0, dirData, dirInode.size);

    uint32_t offset = 0;
    struct VfsNode *lastChild = NULL;

    while (offset < dirInode.size) {
        struct Ext2DirEntry *entry = (struct Ext2DirEntry *)(dirData + offset);
        if (entry->recLen == 0)
            break;

        if (entry->inode != 0) {
            char name[64];
            size_t nlen = entry->nameLen;
            if (nlen > 63)
                nlen = 63;

            memcpy(name, entry->name, nlen);
            name[nlen] = '\0';

            if (strcmp(name, ".") != 0 && strcmp(name, "..") != 0) {
                struct Ext2Inode childInode;
                if (ext2ReadInode(entry->inode, &childInode) == 0) {
                    struct VfsNode *child = (struct VfsNode *)kMalloc(sizeof(struct VfsNode));
                    if (child) {
                        memset(child, 0, sizeof(struct VfsNode));
                        strncpy(child->name, name, sizeof(child->name) - 1);
                        child->size = childInode.size;
                        child->type = (childInode.mode & EXT2_S_IFDIR) ? DIR : REGULAR;
                        child->ops = &ext2Ops;
                        child->deviceData = (void *)entry->inode;
                        child->parent = dirNode;

                        if (!dirNode->firstChild) {
                            dirNode->firstChild = child;
                        } else if (lastChild) {
                            lastChild->nextSibling = child;
                        }
                        lastChild = child;
                        dirNode->numChild++;

                        if (child->type == DIR) {
                            ext2PopulateDirectory(child, entry->inode);
                        }
                    }
                }
            }
        }

        offset += entry->recLen;
    }

    kFree(dirData);
}

struct VfsNode *ext2Mount(const struct BlockDevice *device) {
    if (!device)
        return NULL;
    ext2Device = device;

    if (bcacheReadBlock(device, 1, &sb) != 0) {
        kprintf("EXT2: Failed to read superblock from device 0x%x\n", device->id);
        return NULL;
    }

    if (sb.magic != EXT2_MAGIC) {
        kprintf("EXT2: Invalid magic 0x%x (expected 0x%x)\n", sb.magic, EXT2_MAGIC);
        return NULL;
    }

    if (sb.logBlockSize != 0 || !sb.blocksPerGroup || !sb.inodesPerGroup ||
        !sb.blocksCount || sb.blocksCount > device->blockCount) {
        kprintf("EXT2: Expected a 1 KiB block filesystem within the device\n");
        return NULL;
    }

    numGroups = 1 + (sb.blocksCount - 1) / sb.blocksPerGroup;
    if (numGroups > blockSize / sizeof(struct Ext2GroupDesc)) {
        kprintf("EXT2: Group descriptor table does not fit in one block\n");
        return NULL;
    }

    uint32_t descTableBlock = 2;
    size_t descTableBytes = numGroups * sizeof(struct Ext2GroupDesc);

    groupDescs = (struct Ext2GroupDesc *)kMalloc(descTableBytes);
    if (!groupDescs) {
        kprintf("EXT2: Failed to allocate memory for group descriptors\n");
        return NULL;
    }

    struct Buffer *gb = bcacheGet(device, descTableBlock);
    if (!gb) {
        kprintf("EXT2: Failed to read group descriptor table block %d\n", descTableBlock);
        kFree(groupDescs);
        groupDescs = NULL;
        return NULL;
    }
    memcpy(groupDescs, gb->data, descTableBytes);
    bcacheRelease(gb);

    memset(&ext2RootDir, 0, sizeof(ext2RootDir));
    strcpy(ext2RootDir.name, "/");
    ext2RootDir.type = DIR;
    ext2RootDir.parent = NULL;
    ext2RootDir.ops = &ext2Ops;
    ext2RootDir.deviceData = (void *)2;

    ext2PopulateDirectory(&ext2RootDir, 2);

    return &ext2RootDir;
}
