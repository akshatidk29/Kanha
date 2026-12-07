#include "mm/pmm.h"
#include "mm/paging.h"
#include "mm/heap.h"
#include "mm/anonymous.h"
#include "task/process.h"
#include "lib/kprintf.h"
#include "lib/string.h"
#include "fs/vfs.h"
#include "syscall/syscall.h"
#include "task/scheduler.h"
#include "task/lock.h"
#include "core/trace.h"

extern void jumpToUserMode(uint32_t userIp, uint32_t userSp);

static uint32_t nextPid = 1;
static struct Process kernelProcess;
static volatile int orphansPending;

static volatile int processCount = 0;
struct Process *processTable[MAX_PROCESSES];

static uint32_t allocatePid(void) {
    uint32_t flags = disableInterrupts();
    uint32_t pid = nextPid++;
    restoreInterrupts(flags);
    return pid;
}

static int addProcess(struct Process *proc) {
    if (!proc)
        return -1;

    uint32_t flags = disableInterrupts();
    if (processCount >= MAX_PROCESSES) {
        restoreInterrupts(flags);
        return -1;
    }

    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (processTable[i] == NULL) {
            processTable[i] = proc;
            processCount++;
            restoreInterrupts(flags);
            return 0;
        }
    }

    restoreInterrupts(flags);
    return -1;
}

static int removeProcess(struct Process *proc) {
    if (!proc)
        return -1;

    uint32_t flags = disableInterrupts();
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (processTable[i] == proc) {
            processTable[i] = NULL;
            processCount--;
            restoreInterrupts(flags);
            return 0;
        }
    }

    restoreInterrupts(flags);
    return -1;
}

struct Process *processFindByPid(uint32_t pid) {
    uint32_t flags = disableInterrupts();
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (processTable[i] && processTable[i]->pid == pid) {
            struct Process *proc = processTable[i];
            restoreInterrupts(flags);
            return proc;
        }
    }
    restoreInterrupts(flags);
    return NULL;
}

void processInitialize(void) {
    for (int i = 0; i < MAX_PROCESSES; i++) {
        processTable[i] = NULL;
    }
    processCount = 0;

    kernelProcess.pid = 0;
    kernelProcess.state = PROCESS_RUNNING;
    kernelProcess.exitCode = 0;
    strcpy(kernelProcess.cwd, "/");
    kernelProcess.addressSpace.pageDirectory = getKernelPageDirectory();
    kernelProcess.entryPoint = 0;
    kernelProcess.userStackTop = 0;

    struct Thread *mainThread = scheduledThread();
    kernelProcess.mainThread = mainThread;
    kernelProcess.threadList = mainThread;
    kernelProcess.threadCount = 1;
    kernelProcess.parent = NULL;

    if (mainThread) {
        mainThread->process = &kernelProcess;
        mainThread->procNext = NULL;
    }

    addProcess(&kernelProcess);
}

static void processEntry(void *arg) { 
    struct Process *proc = (struct Process *)arg;

    switchAddressSpace(&proc->addressSpace);
    LAB_TRACE("user-entry", "ip", proc->entryPoint, "sp", proc->userStackTop);
    jumpToUserMode(proc->entryPoint, proc->userStackTop);
}

static void freeUserCodePages(struct AddressSpace *as) {
    if (!as)
        return;
    for (uint32_t p = 0; p < USER_CODE_PAGES; p++) {
        uint32_t phys = 0;
        if (addressSpaceGetPhysicalAddress(as, 0x00400000 + p * PAGE_SIZE, &phys) == 0 && phys) {
            pmmDeallocateFrame(phys);
        }
    }
}

static struct Process *processCreate(const uint8_t *code, uint32_t codeSize) {
    if (!code || codeSize == 0 || codeSize > USER_CODE_PAGES * PAGE_SIZE) {
        return NULL;
    }

    uint32_t flags = disableInterrupts();
    if (processCount >= MAX_PROCESSES) {
        restoreInterrupts(flags);
        return NULL;
    }
    restoreInterrupts(flags);

    struct Process *proc = (struct Process *)kMalloc(sizeof(struct Process));
    if (!proc) {
        return NULL;
    }
    memset(proc, 0, sizeof(struct Process));
    proc->files[0].type = FD_CONSOLE_IN;
    proc->files[1].type = FD_CONSOLE_OUT;
    proc->files[2].type = FD_CONSOLE_OUT;

    proc->pid = allocatePid();
    proc->state = PROCESS_CREATED;
    strcpy(proc->cwd, "/");
    proc->exitCode = 0;
    proc->parent = currentProcess();

    // Private AddressSpace
    if (createAddressSpace(&proc->addressSpace) != 0) {
        kFree(proc);
        return NULL;
    }

    // Map User Code Pages
    for (uint32_t p = 0; p < USER_CODE_PAGES; p++) {
        uint32_t codePhys = pmmAllocateFrame();
        if (!codePhys) {
            freeUserCodePages(&proc->addressSpace);
            destroyAddressSpace(&proc->addressSpace);
            kFree(proc);
            return NULL;
        }

        if (addressSpaceMapPage(&proc->addressSpace, 0x00400000 + p * PAGE_SIZE, codePhys, PAGE_USER | PAGE_WRITABLE) != 0) {
            pmmDeallocateFrame(codePhys);
            freeUserCodePages(&proc->addressSpace);
            destroyAddressSpace(&proc->addressSpace);
            kFree(proc);
            return NULL;
        }

        uint8_t *codeVirt = (uint8_t *)PHYS_TO_VIRT(codePhys);
        memset(codeVirt, 0, PAGE_SIZE);

        if (p * PAGE_SIZE < codeSize) {
            uint32_t offset = p * PAGE_SIZE;
            uint32_t chunk = codeSize - offset;
            if (chunk > PAGE_SIZE) {
                chunk = PAGE_SIZE;
            }
            for (uint32_t i = 0; i < chunk; i++) {
                codeVirt[i] = code[offset + i];
            }
        }
    }
    proc->entryPoint = 0x00400000;

    // Map User Stack Page
    uint32_t stackPhys = pmmAllocateFrame();
    if (!stackPhys) {
        freeUserCodePages(&proc->addressSpace);
        destroyAddressSpace(&proc->addressSpace);
        kFree(proc);
        return NULL;
    }

    if (addressSpaceMapPage(&proc->addressSpace, 0x00800000, stackPhys, PAGE_USER | PAGE_WRITABLE) != 0) {
        pmmDeallocateFrame(stackPhys);
        freeUserCodePages(&proc->addressSpace);
        destroyAddressSpace(&proc->addressSpace);
        kFree(proc);
        return NULL;
    }
    uint32_t userStackTop = 0x00800000 + PAGE_SIZE - 16;
    uint8_t *kStackBase = (uint8_t *)PHYS_TO_VIRT(stackPhys);
    userStackTop -= 4;
    *(uint32_t *)(kStackBase + (userStackTop - 0x00800000)) = 0; // argv = NULL
    userStackTop -= 4;
    *(uint32_t *)(kStackBase + (userStackTop - 0x00800000)) = 0; // argc = 0
    proc->userStackTop = userStackTop;

    // Create the main thread for this process
    struct Thread *thread = threadCreate(processEntry, proc);
    if (!thread) {
        pmmDeallocateFrame(stackPhys);
        freeUserCodePages(&proc->addressSpace);
        destroyAddressSpace(&proc->addressSpace);
        kFree(proc);
        return NULL;
    }

    thread->process = proc;
    thread->procNext = NULL;
    proc->mainThread = thread;
    proc->threadList = thread;
    proc->threadCount = 1;
    proc->state = PROCESS_RUNNING;

    if (addProcess(proc) != 0) {
        kFree(thread->kernelStack);
        kFree(thread);
        pmmDeallocateFrame(stackPhys);
        freeUserCodePages(&proc->addressSpace);
        destroyAddressSpace(&proc->addressSpace);
        kFree(proc);
        return NULL;
    }

    readyThreadsPush(thread);
    return proc;
}

struct Process *processSpawn(const char *path) {
    struct VfsNode *node = vfsOpen(path);
    if (!node || node->type != REGULAR)
        return NULL;

    uint32_t size = node->size;
    if (size == 0 || size > USER_CODE_PAGES * PAGE_SIZE)
        return NULL;

    uint8_t *code = kMalloc(size);
    if (!code)
        return NULL;

    struct Process *proc = NULL;
    if (vfsRead(node, 0, code, size) == (int)size)
        proc = processCreate(code, size);
    kFree(code);
    return proc;
}

struct Process *processFork(struct SyscallFrame *parentFrame) {
    if (!parentFrame)
        return NULL;

    uint32_t flags = disableInterrupts();
    if (processCount >= MAX_PROCESSES) {
        restoreInterrupts(flags);
        return NULL;
    }
    restoreInterrupts(flags);

    struct Process *parentProc = currentProcess();
    if (!parentProc)
        return NULL;

    struct Process *childProc = (struct Process *)kMalloc(sizeof(struct Process));
    if (!childProc)
        return NULL;
    memset(childProc, 0, sizeof(struct Process));

    childProc->pid = allocatePid();
    childProc->state = PROCESS_CREATED;
    strcpy(childProc->cwd, parentProc->cwd);
    childProc->exitCode = 0;
    childProc->parent = parentProc;

    // Private AddressSpace
    if (createAddressSpace(&childProc->addressSpace) != 0) {
        kFree(childProc);
        return NULL;
    }

    // Map User Code Pages
    for (uint32_t p = 0; p < USER_CODE_PAGES; p++) {
        uint32_t childCodePhys = pmmAllocateFrame();
        if (!childCodePhys) {
            freeUserCodePages(&childProc->addressSpace);
            destroyAddressSpace(&childProc->addressSpace);
            kFree(childProc);
            return NULL;
        }

        if (addressSpaceMapPage(&childProc->addressSpace, 0x00400000 + p * PAGE_SIZE, childCodePhys, PAGE_USER | PAGE_WRITABLE) != 0) {
            pmmDeallocateFrame(childCodePhys);
            freeUserCodePages(&childProc->addressSpace);
            destroyAddressSpace(&childProc->addressSpace);
            kFree(childProc);
            return NULL;
        }

        uint32_t parentCodePhys = 0;
        addressSpaceGetPhysicalAddress(&parentProc->addressSpace, 0x00400000 + p * PAGE_SIZE, &parentCodePhys);
        if (parentCodePhys) {
            memcpy((void *)PHYS_TO_VIRT(childCodePhys), (void *)PHYS_TO_VIRT(parentCodePhys), PAGE_SIZE);
        } else {
            memset((void *)PHYS_TO_VIRT(childCodePhys), 0, PAGE_SIZE);
        }
    }
    
    // Map User Stack Page
    uint32_t childStackPhys = pmmAllocateFrame();
    if (!childStackPhys) {
        freeUserCodePages(&childProc->addressSpace);
        destroyAddressSpace(&childProc->addressSpace);
        kFree(childProc);
        return NULL;
    }

    if (addressSpaceMapPage(&childProc->addressSpace, 0x00800000, childStackPhys, PAGE_USER | PAGE_WRITABLE) != 0) {
        pmmDeallocateFrame(childStackPhys);
        freeUserCodePages(&childProc->addressSpace);
        destroyAddressSpace(&childProc->addressSpace);
        kFree(childProc);
        return NULL;
    }

    uint32_t parentStackPhys = 0;
    addressSpaceGetPhysicalAddress(&parentProc->addressSpace, 0x00800000, &parentStackPhys);
    memcpy((void *)PHYS_TO_VIRT(childStackPhys), (void *)PHYS_TO_VIRT(parentStackPhys), PAGE_SIZE);

    extern void forkReturn(void);
    childProc->entryPoint = parentProc->entryPoint;
    childProc->userStackTop = parentProc->userStackTop;

    void *kstack = kMalloc(STACK_SIZE);
    if (!kstack) {
        pmmDeallocateFrame(childStackPhys);
        freeUserCodePages(&childProc->addressSpace);
        destroyAddressSpace(&childProc->addressSpace);
        kFree(childProc);
        return NULL;
    }

    struct Thread *childThread = (struct Thread *)kMalloc(sizeof(struct Thread));
    if (!childThread) {
        pmmDeallocateFrame(childStackPhys);
        freeUserCodePages(&childProc->addressSpace);
        destroyAddressSpace(&childProc->addressSpace);
        kFree(kstack);
        kFree(childProc);
        return NULL;
    }

    childThread->tid = childProc->pid;
    childThread->sleepTime = 0;
    childThread->kernelStack = kstack;
    childThread->process = childProc;
    childThread->schedNext = NULL;
    childThread->waitingOn = NULL;
    childThread->procNext = NULL;

    uint8_t *stackTop = (uint8_t *)kstack + STACK_SIZE;
    
    stackTop -= sizeof(struct SyscallFrame);
    struct SyscallFrame *childFrame = (struct SyscallFrame *)stackTop;
    *childFrame = *parentFrame;
    
    childFrame->eax = 0;
    uint32_t *sp = (uint32_t *)childFrame;
    *(--sp) = (uint32_t)forkReturn; // EIP for switchContext's 'ret'
    *(--sp) = 0;                    // EBP
    *(--sp) = 0;                    // EBX
    *(--sp) = 0;                    // ESI
    *(--sp) = 0;                    // EDI
    *(--sp) = 0x202;                // EFLAGS (Interrupts enabled)

    childThread->stackPointer = sp;
    childProc->mainThread = childThread;
    childProc->threadList = childThread;
    childProc->threadCount = 1;
    childProc->state = PROCESS_RUNNING;

    int cloned = anonymousClone(&childProc->addressSpace, &parentProc->addressSpace);
    uint32_t publishFlags = disableInterrupts();
    if (cloned != 0 || parentProc->state == PROCESS_TERMINATED || addProcess(childProc) != 0) {
        restoreInterrupts(publishFlags);
        kFree(childThread);
        kFree(kstack);
        pmmDeallocateFrame(childStackPhys);
        freeUserCodePages(&childProc->addressSpace);
        destroyAddressSpace(&childProc->addressSpace);
        kFree(childProc);
        return NULL;
    }

    for (int i = 0; i < MAX_FD; i++) {
        childProc->files[i] = parentProc->files[i];
        descriptorRetain(&childProc->files[i]);
    }
    readyThreadsPush(childThread);
    restoreInterrupts(publishFlags);
    return childProc;
}

#define MAX_EXEC_ARGS 16
#define MAX_EXEC_ARG_BYTES 1024

int processExec(struct SyscallFrame *frame, const char *path, const char **argv) {
    if (!frame || !path)
        return -1;

    struct Process *proc = currentProcess();
    if (!proc || userPrepareString(&proc->addressSpace, path) != 0)
        return -1;

    struct VfsNode *node = vfsOpen(path);
    if (!node || node->type != REGULAR)
        return -1;
    uint32_t size = node->size;
    if (!size || size > USER_CODE_PAGES * PAGE_SIZE)
        return -1;

    // Buffer arguments into kernel memory before modifying user address space
    char argBytes[MAX_EXEC_ARG_BYTES];
    char *kargs[MAX_EXEC_ARGS];
    size_t remaining = sizeof(argBytes);
    int argc = 0;

    if (argv) {
        for (;;) {
            if (userPrepareRange(&proc->addressSpace, &argv[argc], sizeof(argv[argc]), 0) != 0)
                return -1;
            const char *arg = argv[argc];
            if (!arg)
                break;
            if (argc == MAX_EXEC_ARGS || userPrepareString(&proc->addressSpace, arg) != 0)
                return -1;

            size_t length = strlen(arg) + 1;
            if (length > remaining)
                return -1;
            kargs[argc] = argBytes + sizeof(argBytes) - remaining;
            memcpy(kargs[argc++], arg, length);
            remaining -= length;
        }
    }

    uint8_t *image = kMalloc(size);
    if (!image)
        return -1;
    if (vfsRead(node, 0, image, size) != (int)size) {
        kFree(image);
        return -1;
    }

    // Terminate all sibling threads
    struct Thread *curr = scheduledThread();
    struct Thread *t = proc->threadList;
    while (t) {
        if (t != curr) {
            schedulerTerminateThread(t);
        }
        t = t->procNext;
    }
    proc->mainThread = curr;
    proc->threadList = curr;
    curr->procNext = NULL;
    proc->threadCount = 1;

    anonymousRelease(&proc->addressSpace);

    for (uint32_t p = 0; p < USER_CODE_PAGES; p++) {
        uint32_t codePhys = 0;
        addressSpaceGetPhysicalAddress(&proc->addressSpace, 0x00400000 + p * PAGE_SIZE, &codePhys);
        if (codePhys) {
            memset((void *)PHYS_TO_VIRT(codePhys), 0, PAGE_SIZE);
            if (p * PAGE_SIZE < size) {
                uint32_t offset = p * PAGE_SIZE;
                uint32_t chunk = size - offset;
                if (chunk > PAGE_SIZE) {
                    chunk = PAGE_SIZE;
                }
                memcpy(PHYS_TO_VIRT(codePhys), image + offset, chunk);
            }
        }
    }

    kFree(image);

    uint32_t stackPhys = 0;
    addressSpaceGetPhysicalAddress(&proc->addressSpace, 0x00800000, &stackPhys);
    memset((void *)PHYS_TO_VIRT(stackPhys), 0, PAGE_SIZE);

    // Build the initial user stack
    uint32_t userStackTop = 0x00800000 + PAGE_SIZE;
    uint8_t *kStackBase = (uint8_t *)PHYS_TO_VIRT(stackPhys);
    uint32_t userArgvPointers[MAX_EXEC_ARGS];

    if (argc > 0) {
        // Copy strings onto user stack from top downwards
        for (int i = argc - 1; i >= 0; i--) {
            size_t slen = strlen(kargs[i]) + 1;
            userStackTop -= slen;
            memcpy(kStackBase + (userStackTop - 0x00800000), kargs[i], slen);
            userArgvPointers[i] = userStackTop;
        }

        // Align to 4-byte boundary
        userStackTop &= ~3;

        // Push argv[argc] = NULL
        userStackTop -= 4;
        *(uint32_t *)(kStackBase + (userStackTop - 0x00800000)) = 0;

        // Push argv[argc-1] .. argv[0]
        for (int i = argc - 1; i >= 0; i--) {
            userStackTop -= 4;
            *(uint32_t *)(kStackBase + (userStackTop - 0x00800000)) = userArgvPointers[i];
        }
        uint32_t userArgvBase = userStackTop;

        // Push pointer to argv array
        userStackTop -= 4;
        *(uint32_t *)(kStackBase + (userStackTop - 0x00800000)) = userArgvBase;

        // Push argc
        userStackTop -= 4;
        *(uint32_t *)(kStackBase + (userStackTop - 0x00800000)) = (uint32_t)argc;
    } else {
        // No arguments: push argv = NULL, argc = 0
        userStackTop -= 4;
        *(uint32_t *)(kStackBase + (userStackTop - 0x00800000)) = 0;

        userStackTop -= 4;
        *(uint32_t *)(kStackBase + (userStackTop - 0x00800000)) = 0;
    }

    frame->eip = 0x00400000;
    frame->userEsp = userStackTop;
    frame->eax = 0;
    frame->ebx = 0;
    frame->ecx = 0;
    frame->edx = 0;
    frame->esi = 0;
    frame->edi = 0;
    frame->ebp = 0;

    return 0;
}   

struct Process *currentProcess(void) {
    struct Thread *curr = scheduledThread();
    if (!curr)
        return NULL;
    return curr->process;
}

static int foregroundPid = -1;

int processGetForeground(void) {
    return foregroundPid;
}

void processSetForeground(int pid) {
    foregroundPid = pid;
}

// Called with interrupts disabled before the terminating process can be reaped.
static void adoptChildren(struct Process *parent) {
    for (int i = 0; i < MAX_PROCESSES; i++) {
        struct Process *child = processTable[i];
        if (child && child->parent == parent) {
            child->parent = &kernelProcess;
            if (child->state == PROCESS_TERMINATED)
                orphansPending = 1;
        }
    }
    if (parent->parent == &kernelProcess)
        orphansPending = 1;
}

static void closeProcessDescriptors(struct Process *proc) {
    for (int i = 0; i < MAX_FD; i++)
        descriptorClose(&proc->files[i]);
}

int processKill(int pid, int exitCode) {
    if (pid <= 0)
        return -1;

    uint32_t flags = disableInterrupts();
    struct Process *target = NULL;
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (processTable[i] && (int)processTable[i]->pid == pid) {
            target = processTable[i];
            break;
        }
    }

    if (!target || target->state == PROCESS_TERMINATED) {
        restoreInterrupts(flags);
        return -1;
    }

    target->exitCode = exitCode;
    target->state = PROCESS_TERMINATED;

    struct Thread *t = target->threadList;
    while (t) {
        schedulerTerminateThread(t);
        t = t->procNext;
    }

    adoptChildren(target);
    closeProcessDescriptors(target);
    LAB_TRACE("process-kill", "target", pid, "status", exitCode);
    restoreInterrupts(flags);
    return 0;
}

void processExit(int exitCode) {
    disableInterrupts();
    struct Process *proc = currentProcess();
    if (!proc || proc->state == PROCESS_TERMINATED) {
        threadExit();
        return;
    }

    proc->exitCode = exitCode;
    proc->state = PROCESS_TERMINATED;
    LAB_TRACE("process-exit", "status", exitCode, "parent", proc->parent ? proc->parent->pid : 0);

    struct Thread *curr = scheduledThread();
    struct Thread *t = proc->threadList;
    while (t) {
        if (t != curr) {
            schedulerTerminateThread(t);
        }
        t = t->procNext;
    }

    adoptChildren(proc);
    closeProcessDescriptors(proc);
    threadExit();
}

static void destroyProcess(struct Process *target) {
    freeUserCodePages(&target->addressSpace);
    uint32_t stackPhys = 0;
    if (addressSpaceGetPhysicalAddress(&target->addressSpace, 0x00800000, &stackPhys) == 0 && stackPhys) {
        pmmDeallocateFrame(stackPhys);
    }
    destroyAddressSpace(&target->addressSpace);

    struct Thread *t = target->threadList;
    while (t) {
        struct Thread *nextT = t->procNext;
        if (t->kernelStack) {
            kFree(t->kernelStack);
        }
        kFree(t);
        t = nextT;
    }

    kFree(target);
}

void processReapOrphans(void) {
    if (!orphansPending)
        return;

    uint32_t flags = disableInterrupts();
    if (scheduledThread()->state == THREAD_TERMINATED) {
        restoreInterrupts(flags);
        return;
    }
    while (orphansPending) {
        struct Process *target = NULL;
        for (int i = 0; i < MAX_PROCESSES; i++) {
            struct Process *entry = processTable[i];
            if (entry && entry->parent == &kernelProcess &&
                entry->state == PROCESS_TERMINATED && entry != currentProcess()) {
                target = entry;
                processTable[i] = NULL;
                processCount--;
                break;
            }
        }
        if (!target) {
            orphansPending = 0;
            break;
        }
        restoreInterrupts(flags);
        LAB_TRACE("orphan-reaped", "child", target->pid, "status", target->exitCode);
        destroyProcess(target);
        flags = disableInterrupts();
    }
    restoreInterrupts(flags);
}

int processWaitPid(int pid, int *status, int options) {
    
    struct Process *parent = currentProcess();
    if (!parent)
        return -1;

    if (pid > 0) {
        foregroundPid = pid;
    }

    while (1) {
        int hasChildren = 0;
        struct Process *target = NULL;

        uint32_t flags = disableInterrupts();
        if (pid > 0) {
            for (int i = 0; i < MAX_PROCESSES; i++) {
                if (processTable[i] && processTable[i]->pid == (uint32_t)pid && processTable[i]->parent == parent) {
                    hasChildren = 1;
                    if (processTable[i]->state == PROCESS_TERMINATED) {
                        target = processTable[i];
                    }
                    break;
                }
            }
        } else if (pid == -1) {
            for (int i = 0; i < MAX_PROCESSES; i++) {
                if (processTable[i] && processTable[i]->parent == parent) {
                    hasChildren = 1;
                    if (processTable[i]->state == PROCESS_TERMINATED) {
                        target = processTable[i];
                        break;
                    }
                }
            }
        } else {
            restoreInterrupts(flags);
            if (foregroundPid == pid) {
                foregroundPid = -1;
            }
            return -1;
        }

        if (!hasChildren) {
            restoreInterrupts(flags);
            if (foregroundPid == pid) {
                foregroundPid = -1;
            }
            return -1;
        }

        if (target) {
            if (foregroundPid == (int)target->pid) {
                foregroundPid = -1;
            }
            int childPid = (int)target->pid;
            int childExitCode = target->exitCode;

            for (int i = 0; i < MAX_PROCESSES; i++) {
                if (processTable[i] == target) {
                    processTable[i] = NULL;
                    processCount--;
                    break;
                }
            }
            restoreInterrupts(flags);

            if (status) {
                *status = childExitCode;
            }

            destroyProcess(target);
            LAB_TRACE("process-reaped", "child", childPid, "status", childExitCode);
            return childPid;
        }

        restoreInterrupts(flags);

        if (options & 1) {
            if (foregroundPid == pid) {
                foregroundPid = -1;
            }
            return 0;
        }

        yield();
    }
}
