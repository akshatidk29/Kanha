# Lab 2 · Processes and system calls

Follow the shell as it launches `cat`, then use the trace to distinguish the parent's activity from the child's. The relevant code is in [the shell](../../user/bin/shell.c), [user syscall wrappers](../../user/lib/ulib.c), [the interrupt stubs](../../kernel/arch/x86/interrupts/isr.asm), [the syscall dispatcher](../../kernel/syscall/syscall.c), and [process management](../../kernel/task/process.c).

**Practice.** [Exercise 2 · Two launches, two outcomes](<exercises/Exercise 02.md>)

**Predict.** What will `fork` return in the parent and in the child? When can the parent finish waiting for the child? Which PID opens `/note`?

## Part A · Observe one command

Launch `lab-run` and enter these commands at the Kanha prompt.

```text
writefile /note kanha-lab
cat /note
```

In a second host terminal, filter the trace.

```sh
awk '$2 ~ /^(user-entry|syscall-enter|syscall-return|process-exit|process-reaped)$/' \
    build/labs/lab-trace.log | tail -n 40
```

Find the last shell `fork` return. Its result is the child's PID. Follow the child through `exec`, `open`, `read` and `close`, then find its exit and the parent reaping it. Use [the syscall numbers](../../kernel/syscall/syscallNum.h) to label the rows. The `arg` field holds a file descriptor for read, write and close, open flags for open, or the target PID for waitpid. Fork and exec use zero in that field. The child first returns from fork through the assembly `forkReturn` path with a zero return value. The trace records the parent's C-dispatcher fork return.

A timer interrupt can change when a runnable process gets the CPU. Explain the constraints you can verify from the trace, such as a successful reap following child exit. The trace records selected syscalls, and omits console reads and writes, so the serial prompt and file contents are shown in the guest console. In Kanha, a blocking `waitpid` may repeatedly yield while checking for an exited child. Whether it needs to yield depends on when the child exits.

## Part B · Compare two possible orders

These are illustrative excerpts. Each covers one successful shell command, with unrelated events omitted.

| Event | Order A | Order B |
| --- | ---: | ---: |
| Parent enters `fork` | 1 | 1 |
| Parent returns from `fork` | 2 | 4 |
| Child enters `exec` | 3 | 2 |
| Child finishes `exec` in the kernel | 4 | 3 |
| Child exits | 5 | 5 |
| Parent reaps child | 6 | 6 |

Explain why the child can start before the parent records its return. Identify two order constraints that both excerpts preserve. If the `process-exit` line is missing but the matching successful `process-reaped` line remains, distinguish what you infer from what the trace directly shows.

## Part C · Change the read size

Change the buffer in [cat.c](../../user/bin/cat.c) from 256 bytes to 8. Stop the guest, run `lab-reset` to rebuild and install the changed program, then repeat both commands. The file includes a newline added by `writefile`. Predict the successful read sizes and the final EOF return before checking the logs. Compare the printed output across both versions.

**Submit** the parent and child PIDs with supporting events, the ordering constraints you identified, and the read sizes before and after the buffer change. Explain why the printed file is the same even though the read calls differ.

[Previous lab](<Lab 01.md>) · [Lab index](README.md) · [Next lab](<Lab 03.md>)
