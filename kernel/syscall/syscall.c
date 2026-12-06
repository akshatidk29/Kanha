#include "syscall/syscall.h"
#include "core/trace.h"
#include "drivers/serial.h"
#include "drivers/vga.h"
#include "drivers/stdin.h"
#include "hardware/timer.h"
#include "lib/kprintf.h"
#include "task/thread.h"
#include "task/process.h"
#include "task/scheduler.h"
#include "task/lock.h"
#include "fs/vfs.h"
#include "fs/pipe.h"
#include "lib/string.h"
#include "mm/anonymous.h"
#include "mm/paging.h"

static int prepareUserRange(const void *buffer, size_t length) {
    struct Process *proc = currentProcess();
    return proc ? anonymousPrepareRange(&proc->addressSpace, buffer, length) : -1;
}

static int prepareUserPath(const char *path) {
    struct Process *proc = currentProcess();
    return proc && path ? anonymousPrepareString(&proc->addressSpace, path) : -1;
}

static struct FileDescriptor *getDescriptor(struct Process *proc, int fd) {
    if (!proc || proc->state == PROCESS_TERMINATED || fd < 0 || fd >= MAX_FD ||
        proc->files[fd].type == FD_NONE)
        return NULL;
    return &proc->files[fd];
}

static int findFreeDescriptor(struct Process *proc, int start) {
    for (int i = start; i < MAX_FD; i++) {
        if (proc->files[i].type == FD_NONE)
            return i;
    }
    return -1;
}

static int pipeBufferMapped(struct Process *proc, const void *buffer, uint32_t count) {
    if (count == 0)
        return 1;
    uintptr_t start = (uintptr_t)buffer;
    if (start < ADDRESS_SPACE_USER_START || start >= ADDRESS_SPACE_USER_END ||
        count > ADDRESS_SPACE_USER_END - start)
        return 0;

    uintptr_t last = start + count - 1;
    for (uintptr_t page = start & ~(PAGE_SIZE - 1); page <= last; page += PAGE_SIZE) {
        uint32_t phys;
        if (addressSpaceGetPhysicalAddress(&proc->addressSpace, page, &phys) != 0)
            return 0;
    }
    return 1;
}

static int sysOpen(const char *path, int flags) {
    if (prepareUserPath(path) != 0)
        return -1;

    struct Process *proc = currentProcess();
    int fd = findFreeDescriptor(proc, 3);
    if (fd < 0)
        return -1;

    struct VfsNode *node = vfsOpen(path);
    if (!node && (flags & 0x0040)) // O_CREAT
        node = vfsCreate(path, REGULAR);
    if (!node || node->type != REGULAR)
        return -1;

    uint32_t irqFlags = disableInterrupts();
    if (proc->state == PROCESS_TERMINATED || proc->files[fd].type != FD_NONE) {
        restoreInterrupts(irqFlags);
        return -1;
    }
    proc->files[fd] = (struct FileDescriptor){ .type = FD_FILE, .node = node, .flags = flags };
    restoreInterrupts(irqFlags);
    return fd;
}

static int sysClose(int fd) {
    uint32_t flags = disableInterrupts();
    struct FileDescriptor *file = getDescriptor(currentProcess(), fd);
    if (file)
        descriptorClose(file);
    restoreInterrupts(flags);
    return file ? 0 : -1;
}

static int sysPipe(int *ends) {
    struct Process *proc = currentProcess();
    if (!proc || prepareUserRange(ends, 2 * sizeof(*ends)) != 0 ||
        !pipeBufferMapped(proc, ends, 2 * sizeof(*ends)))
        return -1;

    uint32_t flags = disableInterrupts();
    int reader = findFreeDescriptor(proc, 3);
    int writer = reader < 0 ? -1 : findFreeDescriptor(proc, reader + 1);
    if (proc->state == PROCESS_TERMINATED || writer < 0) {
        restoreInterrupts(flags);
        return -1;
    }

    struct Pipe *pipe = pipeCreate();
    if (!pipe) {
        restoreInterrupts(flags);
        return -1;
    }
    proc->files[reader] = (struct FileDescriptor){ .type = FD_PIPE_READ, .pipe = pipe };
    proc->files[writer] = (struct FileDescriptor){ .type = FD_PIPE_WRITE, .pipe = pipe };
    ends[0] = reader;
    ends[1] = writer;
    restoreInterrupts(flags);
    return 0;
}

static int sysDup2(int oldFd, int newFd) {
    uint32_t flags = disableInterrupts();
    struct Process *proc = currentProcess();
    struct FileDescriptor *source = getDescriptor(proc, oldFd);
    if (!source || newFd < 0 || newFd >= MAX_FD) {
        restoreInterrupts(flags);
        return -1;
    }
    if (oldFd != newFd) {
        descriptorRetain(source);
        descriptorClose(&proc->files[newFd]);
        proc->files[newFd] = *source;
    }
    restoreInterrupts(flags);
    return newFd;
}

static int sysRead(int fd, char *buf, uint32_t len) {
    if (!buf || prepareUserRange(buf, len) != 0)
        return -1;

    uint32_t flags = disableInterrupts();
    struct Process *proc = currentProcess();
    struct FileDescriptor *file = getDescriptor(proc, fd);
    enum DescriptorType type = file ? file->type : FD_NONE;
    if (type == FD_PIPE_READ) {
        int bytes = len == 0 ? 0 : -1;
        if (len && pipeBufferMapped(proc, buf, len))
            bytes = pipeRead(file->pipe, buf, len);
        restoreInterrupts(flags);
        return bytes;
    }
    restoreInterrupts(flags);

    if (type == FD_CONSOLE_IN) {
        uint32_t bytesRead = 0;
        while (bytesRead < len) {
            int c = stdinGetChar();
            if (c == -1) {
                if (bytesRead > 0)
                    break;
                yield();
                continue;
            }
            buf[bytesRead++] = (char)c;
            if ((char)c == '\n')
                break;
        }
        return (int)bytesRead;
    }
    if (type == FD_FILE) {
        int bytes = vfsRead(file->node, file->offset, (uint8_t *)buf, len);
        if (bytes > 0)
            file->offset += bytes;
        return bytes;
    }
    return -1;
}

static int sysWrite(int fd, const char *buf, uint32_t len) {
    if (!buf || prepareUserRange(buf, len) != 0)
        return -1;

    uint32_t flags = disableInterrupts();
    struct Process *proc = currentProcess();
    struct FileDescriptor *file = getDescriptor(proc, fd);
    enum DescriptorType type = file ? file->type : FD_NONE;
    if (type == FD_PIPE_WRITE) {
        int bytes = pipeBufferMapped(proc, buf, len) ? pipeWrite(file->pipe, buf, len) : -1;
        restoreInterrupts(flags);
        return bytes;
    }
    restoreInterrupts(flags);

    if (type == FD_CONSOLE_OUT) {
        for (uint32_t i = 0; i < len; i++) {
            serialWriteChar(buf[i]);
            vgaPutChar(buf[i]);
        }
        return len;
    }
    if (type == FD_FILE) {
        int bytes = vfsWrite(file->node, file->offset, (uint8_t *)buf, len);
        if (bytes > 0)
            file->offset += bytes;
        return bytes;
    }
    return -1;
}

static int sysGetCwd(char *buffer){
    if(!buffer)
        return -1;
    struct Process *proc = currentProcess();
    if(proc && proc->cwd[0] != '\0'){
        if (anonymousPrepareRange(&proc->addressSpace, buffer, strlen(proc->cwd) + 1) != 0)
            return -1;
        strcpy(buffer, proc->cwd);
        return 0;
    }
    return -1;
}

static int sysChDir(const char* path){
    if (prepareUserPath(path) != 0)
        return -1;

    char resolvedPath[128];
    if (vfsResolvePath(path, resolvedPath, sizeof(resolvedPath)) != 0)
        return -1;

    struct VfsNode* node = vfsOpen(resolvedPath);
    if(!node || node->type != DIR)
        return -1;
    
    struct Process* proc = currentProcess();
    if(proc){
        strcpy(proc->cwd, resolvedPath);
        return 0;
    }
    return -1;
}

static int sysMkdir(const char *path) {
    if (prepareUserPath(path) != 0)
        return -1;
    struct VfsNode *node = vfsCreate(path, DIR);
    return (node != NULL) ? 0 : -1;
}

static int sysReadDir(const char* path, char* buf, uint32_t maxLen){
    if (prepareUserPath(path) != 0 || !buf || maxLen < 2 || prepareUserRange(buf, maxLen) != 0)
        return -1;

    struct VfsNode* node = vfsOpen(path);

    if (!node || node->type != DIR)
        return -1;
    
    uint32_t offset = 0;
    uint32_t count = 0;

    struct VfsNode *entry;
    while ((entry = vfsReadDir(node, count)) != NULL) {
        size_t nlen = strlen(entry->name);
        if (offset + nlen + 2 >= maxLen)
            break;

        memcpy(buf + offset, entry->name, nlen);
        offset += nlen;
        buf[offset++] = '\t';
        count++;
    }
    
    buf[offset++] = '\n';
    buf[offset] = '\0';
    return (int)count; 
}


static int sysSpawn(const char* path){
    if (prepareUserPath(path) != 0)
        return -1;
    struct Process *proc = processSpawn(path);
    return proc ? proc->pid : -1;
}

static int sysFork(struct SyscallFrame *frame) {
    struct Process *child = processFork(frame);
    if (!child) 
        return -1;
    return (int)child->pid; 
}

static int sysExec(struct SyscallFrame *frame){
    const char *path = (const char *)frame->ebx;
    const char **argv = (const char **)frame->ecx;
    if(!path)
        return -1;
    return processExec(frame, path, argv);
}


void syscallHandler(struct SyscallFrame *frame) {

    uint32_t syscallNumber = frame->eax;

#ifdef KANHA_TEACHING
    // File calls and process lifecycle are useful here. Skip console polling.
    int traceCall = syscallNumber == SYS_FORK || syscallNumber == SYS_EXEC ||
                    syscallNumber == SYS_WAITPID || syscallNumber == SYS_OPEN ||
                    syscallNumber == SYS_CLOSE ||
                    ((syscallNumber == SYS_READ || syscallNumber == SYS_WRITE) &&
                     (int32_t)frame->ebx >= 3);
    if (traceCall) {
        uint32_t argument = syscallNumber == SYS_FORK || syscallNumber == SYS_EXEC
                            ? 0 : syscallNumber == SYS_OPEN ? frame->ecx : frame->ebx;
        LAB_TRACE("syscall-enter", "number", syscallNumber, "arg", argument);
    }
#endif

    switch (syscallNumber) {
        
        case SYS_EXIT: {
            int status = (int)frame->ebx;
            struct Process *proc = currentProcess();
            if (proc) {
                // kprintf("Process %d exited with code %d\n", proc->pid, status);
                processExit(status);
            }
            break;
        }


        case SYS_WRITE: {
            int fd = (int)frame->ebx;
            const char *buf = (const char *)frame->ecx;
            uint32_t len = (uint32_t)frame->edx;
            frame->eax = sysWrite(fd, buf, len);
            break;
        }

        case SYS_YIELD: {
            yield();
            frame->eax = 0;
            break;
        }

        case SYS_SLEEP: {
            uint32_t ms = (uint32_t)frame->ebx;
            threadSleep(ms);
            frame->eax = 0;
            break;
        }

        case SYS_READ: {
            int fd = (int)frame->ebx;
            char *buf = (char *)frame->ecx;
            uint32_t len = (uint32_t)frame->edx;
            frame->eax = sysRead(fd, buf, len);
            break;
        }

        case SYS_SPAWN: {
            const char *path = (const char*)frame->ebx;
            if(!path){
                frame->eax = -1;
                break;
            }
            frame->eax = sysSpawn(path);
            break; 
        }

        case SYS_READDIR: {
            const char *path = (const char*)frame->ebx;
            char *buf = (char *)frame->ecx;
            uint32_t maxLen = (uint32_t)frame->edx;
            frame->eax = sysReadDir(path, buf, maxLen);
            break; 
        }

        case SYS_FORK: {
            frame->eax = sysFork(frame);
            break;
        }

        case SYS_EXEC: {
            frame->eax = sysExec(frame);
            break;
        }

        case SYS_WAITPID: {
            int pid = (int)frame->ebx;
            int *status = (int *)frame->ecx;
            int options = (int)frame->edx;
            if (status && prepareUserRange(status, sizeof(*status)) != 0)
                frame->eax = -1;
            else
                frame->eax = processWaitPid(pid, status, options);
            break;
        }

        case SYS_OPEN: {
            const char *path = (const char *)frame->ebx;
            int flags = (int)frame->ecx;
            frame->eax = sysOpen(path, flags);
            break;
        }

        case SYS_CLOSE: {
            int fd = (int)frame->ebx;
            frame->eax = sysClose(fd);
            break;
        }

        case SYS_MKDIR: {
            const char *path = (const char *)frame->ebx;
            frame->eax = sysMkdir(path);
            break;
        }

        case SYS_GETCWD: {
            char* buffer = (char*) frame->ebx;
            frame->eax = sysGetCwd(buffer);
            break;
        }

        case SYS_CHDIR: {
            const char *path = (const char *)frame->ebx;
            frame->eax = sysChDir(path);
            break;
        }

        case SYS_TIMER_TICKS: {
            uint64_t value = pitTicks();
            frame->eax = (uint32_t)value;
            frame->edx = (uint32_t)(value >> 32);
            frame->ecx = pitTickFrequency();
            break;
        }

        case SYS_ANON_RESERVE: {
            struct Process *proc = currentProcess();
            frame->eax = proc && proc->pid ? anonymousReserve(&proc->addressSpace, frame->ebx) : 0;
            break;
        }

        case SYS_ANON_RESIDENT: {
            struct Process *proc = currentProcess();
            frame->eax = proc && proc->pid ? anonymousResident(&proc->addressSpace) : 0;
            break;
        }

        case SYS_ANON_RELEASE: {
            struct Process *proc = currentProcess();
            if (proc && proc->pid)
                anonymousRelease(&proc->addressSpace);
            frame->eax = 0;
            break;
        }

        case SYS_PIPE: {
            frame->eax = sysPipe((int *)frame->ebx);
            break;
        }

        case SYS_DUP2: {
            frame->eax = sysDup2((int)frame->ebx, (int)frame->ecx);
            break;
        }

        default: {
            kprintf("Unknown Syscall number: %d\n", syscallNumber);
            frame->eax = -1;
            break;
        }
    }

#ifdef KANHA_TEACHING
    if (traceCall)
        LAB_TRACE("syscall-return", "number", syscallNumber, "result", frame->eax);
#endif
}
