#include "fs/descriptor.h"
#include "fs/pipe.h"

void descriptorRetain(const struct FileDescriptor *fd) {
    if (fd->type == FD_PIPE_READ || fd->type == FD_PIPE_WRITE)
        pipeRetain(fd->pipe, fd->type == FD_PIPE_WRITE);
}

void descriptorClose(struct FileDescriptor *fd) {
    if (fd->type == FD_PIPE_READ || fd->type == FD_PIPE_WRITE)
        pipeClose(fd->pipe, fd->type == FD_PIPE_WRITE);
    *fd = (struct FileDescriptor){0};
}
