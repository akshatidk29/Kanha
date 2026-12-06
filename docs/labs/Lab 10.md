# Lab 10 · Pipes and synchronization

Follow two programs connected by a bounded pipe. Explain when each program can make progress, what wakes it, and how the reader knows when the stream has ended.

## Part A · Predict and run

Read [pipe-demo.c](../../user/bin/pipe-demo.c). The producer sends 768 bytes through a 256-byte buffer. It pauses before writing so that the reader can reach the empty buffer. The consumer pauses after its first 64 bytes so that the producer can fill the buffer. It checks the order of all bytes before reporting EOF.

**Predict.** Which task blocks first? Which condition allows it to continue? What should a read return when the buffer is empty and the last writer has closed?

From the repository root, run the teaching workload.

```sh
cmake -S . -B build/ipc -DKANHA_TEACHING=ON
cmake --build build/ipc --parallel --target lab-ipc
```

The runner saves `summary.txt`, `ipc.console`, and `ipc.trace` in `build/ipc/lab-ipc/`. To run the programs yourself, launch `lab-run` from the same build. Run `lab-reset` first if its interactive guest still has an older set of programs.

```text
pipe-demo send | pipe-demo receive
pipe-demo expect-close | pipe-demo early
pipe-demo empty | pipe-demo eof
```

The shell supports two external commands joined by one `|`. It connects the left command's stdout to the pipe and the right command's stdin to the pipe. Each child closes the original descriptors after `dup2` installs its endpoint. The shell closes both of its copies before waiting.

## Part B · Explain blocking, wakeups, and closure

```sh
awk '$2 ~ /^(pipe-|sched-dispatch$|process-reaped$)/' build/ipc/lab-ipc/ipc.trace
```

Identify the transfer by its `pipe-create` ID. Use that ID to find an empty-buffer `pipe-read-block`, a full-buffer `pipe-write-block`, and the corresponding wake events. The PID on a wake event identifies the task that changed the pipe state. Use the next successful pipe operation or the scheduler trace to see when the waiter ran again.

Follow `pipe-close-write` with `remaining=0` to `pipe-eof`. A reader can still drain buffered bytes after that last close. In the early-reader case, find `pipe-close-read` with `remaining=0` and both `pipe-broken` events. Explain why the first call returns the number of bytes already written and the next call returns `-1`.

Read [the pipe implementation](../../kernel/fs/pipe.c) and [the scheduler wait queue](../../kernel/task/scheduler.c). Explain how the kernel keeps interrupts disabled from the buffer condition check until the current thread joins the wait queue. Then explain why the woken task checks the condition again.

## Part C · Keep one more writer open

Design a small program using `pipe`, `fork`, and `dup2`. Have the producer duplicate its write descriptor, close the original, write a short message through the duplicate, and keep the duplicate open briefly. In the consumer, close all inherited write descriptors before reading. In the parent, close both of its original descriptors before waiting. Predict when the consumer can read the message and when its next read can return EOF. Implement the experiment or annotate the descriptor counts and expected trace events for each step.

**Submit** the prediction, one block-to-wake trace for each endpoint, and an explanation of both EOF and the early-reader outcome. For Part C, include the program and recording or the annotated descriptor sequence.

[Previous lab](<Lab 09.md>) · [Lab index](README.md)
