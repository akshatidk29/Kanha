#include "core/trace.h"
#include "hardware/timer.h"
#include "mm/heap.h"
#include "task/thread.h"
#include "task/lock.h"
#include "lib/kprintf.h"
#include "task/scheduler.h"
#include "task/process.h"

#define BOOT_STACK_TOP (0xC0000000u + 0x90000u)

static uint32_t nextTid = 0;

static void threadEntry(void (*func)(void *), void *arg) {
    func(arg);
    threadExit();
}

// kernelMain as Thread 0
struct Thread* threadInitialize(void) {     

    struct Thread *mainThread = (struct Thread *)kMalloc(sizeof(struct Thread));

    mainThread->tid = nextTid++;
    mainThread->state = THREAD_RUNNING;
    mainThread->sleepTime = 0;
    mainThread->kernelStack = (void*)(BOOT_STACK_TOP - STACK_SIZE);
    mainThread->stackPointer = NULL;
    mainThread->schedNext = NULL;
    mainThread->procNext = NULL;

    mainThread->process = NULL;
    return mainThread;
}

struct Thread *threadCreate(void (*func)(void *), void *arg) {

    void *stack = kMalloc(STACK_SIZE);
    if (!stack)
        return NULL;

    struct Thread *thread = (struct Thread *)kMalloc(sizeof(struct Thread));
    if (!thread) {
        kFree(stack);
        return NULL;
    }

    thread->tid = nextTid++;
    thread->sleepTime = 0;
    thread->kernelStack = stack;
    thread->schedNext = NULL;
    thread->process = currentProcess();
    if (thread->process) {
        thread->procNext = thread->process->threadList;
        thread->process->threadList = thread;
        thread->process->threadCount++;
    } else {
        thread->procNext = NULL;
    }

    uint32_t *top = (uint32_t *)((uint8_t *)stack + STACK_SIZE);

    *(--top) = (uint32_t)arg;               
    *(--top) = (uint32_t)func;              
    *(--top) = 0;                            // Dummy return address for threadEntry
    *(--top) = (uint32_t)threadEntry;        // Return address for switchContext's 'ret'
    *(--top) = 0;                            // EBP
    *(--top) = 0;                            // EBX
    *(--top) = 0;                            // ESI
    *(--top) = 0;                            // EDI
    *(--top) = 0x202;                        // EFLAGS (Interrupts Enabled)

    thread->stackPointer = top;
    readyThreadsPush(thread);

    return thread;
}

void threadExit(void) {
    disableInterrupts();

    struct Thread* currentThread = scheduledThread();
    currentThread->state = THREAD_TERMINATED;

    if (currentThread->process) {
        if (currentThread->process->threadCount > 0) {
            currentThread->process->threadCount--;
        }
        if (currentThread->process->threadCount == 0 && currentThread->process->state != PROCESS_TERMINATED) {
            processExit(0);
        }
    }

    while (1) {
        yield();
        __asm__ volatile("sti; hlt; cli" ::: "memory");
    }
}

void threadSleep(uint32_t tms){

    if(tms != 0){
        uint32_t flags = disableInterrupts();
        struct Thread* currentThread = scheduledThread();
        currentThread->state = THREAD_SLEEPING;
        currentThread->sleepTime = tms;
        LAB_TRACE("thread-sleep", "tid", currentThread->tid, "tick", ticks);
        yield();
        LAB_TRACE("thread-resume", "tid", currentThread->tid, "tick", ticks);
        restoreInterrupts(flags);
    }
}
