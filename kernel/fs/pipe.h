#ifndef KANHA_PIPE_H
#define KANHA_PIPE_H

#include <stdint.h>

struct Pipe;

// Pipe operations run with interrupts disabled, including across a sleep.
struct Pipe *pipeCreate(void);
void pipeRetain(struct Pipe *pipe, int writer);
void pipeClose(struct Pipe *pipe, int writer);
int pipeRead(struct Pipe *pipe, char *buffer, uint32_t count);
int pipeWrite(struct Pipe *pipe, const char *buffer, uint32_t count);

#endif
