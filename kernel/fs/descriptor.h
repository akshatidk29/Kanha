#ifndef KANHA_DESCRIPTOR_H
#define KANHA_DESCRIPTOR_H

#include <stdint.h>

struct VfsNode;
struct Pipe;

enum DescriptorType {
    FD_NONE,
    FD_CONSOLE_IN,
    FD_CONSOLE_OUT,
    FD_FILE,
    FD_PIPE_READ,
    FD_PIPE_WRITE,
};

struct FileDescriptor {
    enum DescriptorType type;
    union {
        struct VfsNode *node;
        struct Pipe *pipe;
    };
    uint32_t offset;
    int flags;
};

// Modify descriptor references with interrupts disabled.
void descriptorRetain(const struct FileDescriptor *fd);
void descriptorClose(struct FileDescriptor *fd);

#endif
