#include "fs/pipe.h"
#include "core/trace.h"
#include "lib/string.h"
#include "task/scheduler.h"

#define PIPE_CAPACITY 256u
#define PIPE_LIMIT 16u

struct Pipe {
    char data[PIPE_CAPACITY];
    uint32_t id;
    uint32_t head;
    uint32_t used;
    uint32_t readers;
    uint32_t writers;
    struct ThreadWaitQueue readWait;
    struct ThreadWaitQueue writeWait;
};

static struct Pipe pipes[PIPE_LIMIT];
static uint32_t nextPipeId = 1;

struct Pipe *pipeCreate(void) {
    for (uint32_t i = 0; i < PIPE_LIMIT; i++) {
        struct Pipe *pipe = &pipes[i];
        if (pipe->readers || pipe->writers)
            continue;
        memset(pipe, 0, sizeof(*pipe));
        pipe->id = nextPipeId++;
        pipe->readers = 1;
        pipe->writers = 1;
        LAB_TRACE("pipe-create", "id", pipe->id, "capacity", PIPE_CAPACITY);
        return pipe;
    }
    return NULL;
}

void pipeRetain(struct Pipe *pipe, int writer) {
    if (writer)
        pipe->writers++;
    else
        pipe->readers++;
}

static void wakeReaders(struct Pipe *pipe) {
    if (pipe->readWait.head) {
        LAB_TRACE("pipe-read-wake", "id", pipe->id, "used", pipe->used);
        schedulerWakeAll(&pipe->readWait);
    }
}

static void wakeWriters(struct Pipe *pipe) {
    if (pipe->writeWait.head) {
        LAB_TRACE("pipe-write-wake", "id", pipe->id, "used", pipe->used);
        schedulerWakeAll(&pipe->writeWait);
    }
}

void pipeClose(struct Pipe *pipe, int writer) {
    if (writer) {
        pipe->writers--;
        LAB_TRACE("pipe-close-write", "id", pipe->id, "remaining", pipe->writers);
        if (!pipe->writers)
            wakeReaders(pipe);
    } else {
        pipe->readers--;
        LAB_TRACE("pipe-close-read", "id", pipe->id, "remaining", pipe->readers);
        if (!pipe->readers)
            wakeWriters(pipe);
    }
}

int pipeRead(struct Pipe *pipe, char *buffer, uint32_t count) {
    while (pipe->used == 0) {
        if (!pipe->writers) {
            LAB_TRACE("pipe-eof", "id", pipe->id, "used", 0);
            return 0;
        }
        LAB_TRACE("pipe-read-block", "id", pipe->id, "used", pipe->used);
        schedulerBlock(&pipe->readWait);
    }

    if (count > pipe->used)
        count = pipe->used;
    for (uint32_t i = 0; i < count; i++) {
        buffer[i] = pipe->data[pipe->head];
        pipe->head = (pipe->head + 1) % PIPE_CAPACITY;
    }
    pipe->used -= count;
    LAB_TRACE("pipe-read", "id", pipe->id, "bytes", count);
    wakeWriters(pipe);
    return (int)count;
}

int pipeWrite(struct Pipe *pipe, const char *buffer, uint32_t count) {
    uint32_t written = 0;
    while (written < count) {
        if (!pipe->readers) {
            LAB_TRACE("pipe-broken", "id", pipe->id, "written", written);
            return written ? (int)written : -1;
        }
        if (pipe->used == PIPE_CAPACITY) {
            LAB_TRACE("pipe-write-block", "id", pipe->id, "used", pipe->used);
            schedulerBlock(&pipe->writeWait);
            continue;
        }

        uint32_t chunk = PIPE_CAPACITY - pipe->used;
        if (chunk > count - written)
            chunk = count - written;
        uint32_t tail = (pipe->head + pipe->used) % PIPE_CAPACITY;
        for (uint32_t i = 0; i < chunk; i++)
            pipe->data[(tail + i) % PIPE_CAPACITY] = buffer[written + i];
        pipe->used += chunk;
        written += chunk;
        LAB_TRACE("pipe-write", "id", pipe->id, "bytes", chunk);
        wakeReaders(pipe);
    }
    return (int)written;
}
