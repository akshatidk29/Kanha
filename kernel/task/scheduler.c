#include <stddef.h>

#include "core/trace.h"
#include "hardware/timer.h"
#include "hardware/tss.h"
#include "task/lock.h"
#include "task/policy.h"
#include "task/process.h"
#include "task/scheduler.h"

struct ThreadQueue {
    struct Thread *head;
    struct Thread *tail;
};

static struct Thread *currentThread;
static struct Thread *idleThread;
static struct ThreadQueue readyQueue;
static struct ThreadQueue sleepQueue;
static const struct SchedulerPolicy *const policy = &KANHA_SCHEDULER_POLICY;

void schedulerInitialize(void) {
    idleThread = threadInitialize();
    currentThread = idleThread;
    processInitialize();
    LAB_TRACE("sched-policy", "id", policy->id, "tick", ticks);
}

struct Thread *scheduledThread(void) {
    return currentThread;
}

static void queuePush(struct ThreadQueue *queue, struct Thread *thread) {
    thread->schedNext = NULL;
    if (queue->tail)
        queue->tail->schedNext = thread;
    else
        queue->head = thread;
    queue->tail = thread;
}

static void queueUnlink(struct ThreadQueue *queue, struct Thread *previous, struct Thread *thread) {
    if (previous)
        previous->schedNext = thread->schedNext;
    else
        queue->head = thread->schedNext;

    if (queue->tail == thread)
        queue->tail = previous;
    thread->schedNext = NULL;
}

static void queueRemove(struct ThreadQueue *queue, struct Thread *thread) {
    struct Thread *previous = NULL;
    for (struct Thread *entry = queue->head; entry; entry = entry->schedNext) {
        if (entry == thread) {
            queueUnlink(queue, previous, thread);
            return;
        }
        previous = entry;
    }
}

void readyThreadsPush(struct Thread *thread) {
    uint32_t flags = disableInterrupts();
    thread->state = THREAD_READY;
    queuePush(&readyQueue, thread);
    LAB_TRACE("sched-ready", "tid", thread->tid, "tick", ticks);
    restoreInterrupts(flags);
}

void schedulerTerminateThread(struct Thread *thread) {
    uint32_t flags = disableInterrupts();
    if (thread->state == THREAD_READY)
        queueRemove(&readyQueue, thread);
    else if (thread->state == THREAD_SLEEPING)
        queueRemove(&sleepQueue, thread);
    else if (thread->state == THREAD_BLOCKED) {
        struct Thread **link = &thread->waitingOn->head;
        while (*link && *link != thread)
            link = &(*link)->schedNext;
        if (*link)
            *link = thread->schedNext;
        thread->waitingOn = NULL;
        thread->schedNext = NULL;
    }
    thread->state = THREAD_TERMINATED;
    restoreInterrupts(flags);
}

void schedulerBlock(struct ThreadWaitQueue *queue) {
    currentThread->state = THREAD_BLOCKED;
    currentThread->waitingOn = queue;
    currentThread->schedNext = queue->head;
    queue->head = currentThread;
    yield();
}

void schedulerWakeAll(struct ThreadWaitQueue *queue) {
    while (queue->head) {
        struct Thread *thread = queue->head;
        queue->head = thread->schedNext;
        thread->waitingOn = NULL;
        readyThreadsPush(thread);
    }
}

void yield(void) {
    uint32_t flags = disableInterrupts();
    struct Thread *prev = currentThread;
    struct Thread *next = policy->pickNext(readyQueue.head);

    if (next) {
        queueRemove(&readyQueue, next);
    } else if (prev != idleThread && prev->state != THREAD_RUNNING) {
        next = idleThread;
    } else {
        restoreInterrupts(flags);
        return;
    }

    if (prev == idleThread) {
        prev->state = THREAD_READY;
    } else if (prev->state == THREAD_RUNNING) {
        readyThreadsPush(prev);
    } else if (prev->state == THREAD_SLEEPING) {
        queuePush(&sleepQueue, prev);
    }

    next->state = THREAD_RUNNING;
    currentThread = next;

    if (next->kernelStack)
        tssSetKernelStack((uint32_t)next->kernelStack + STACK_SIZE);

    if (next->process != prev->process)
        switchAddressSpace(&next->process->addressSpace);

    LAB_TRACE("sched-dispatch", "tid", next->tid, "tick", ticks);
    switchContext(&prev->stackPointer, next->stackPointer);
    restoreInterrupts(flags);
}

void schedulerTimer(void) {
    struct Thread *previous = NULL;
    struct Thread *thread = sleepQueue.head;
    while (thread) {
        struct Thread *next = thread->schedNext;
        if (--thread->sleepTime == 0) {
            queueUnlink(&sleepQueue, previous, thread);
            readyThreadsPush(thread);
            LAB_TRACE("thread-wake", "tid", thread->tid, "tick", ticks);
        } else {
            previous = thread;
        }
        thread = next;
    }

    if (currentThread == idleThread || currentThread->state == THREAD_TERMINATED) {
        yield();
    } else if (policy->shouldPreempt(ticks)) {
        LAB_TRACE("sched-quantum", "tid", currentThread->tid, "tick", ticks);
        yield();
    }
}
