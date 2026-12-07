# Exercise 2 · Two launches, two outcomes

Complete [Lab 2](<../Lab 02.md>) before starting.

Two `cat` commands launched from the same shell return different exit statuses. The error could arise while launching the program or while opening its input. Locate the first point where the two executions diverge.

## Collect the evidence

Start a fresh `lab-run` session and enter these commands at the Kanha prompt.

```text
cat /does-not-exist
writefile /audit-note kanha-lab
cat /audit-note
```

Save the console and `build/labs/lab-trace.log` before restarting. Identify each `cat` child by matching the shell's fork return to its PID. Use the syscall numbers in Lab 2 to find the open and read results.

## Investigate

1. For each child, find the successful `exec`, the result of `open`, and the reap status. Which event first distinguishes the failed command from the successful one?
2. Count the successful data bytes and the EOF read for the second `cat`. Use the syscall return values and the visible newline.
3. A teammate says that the failure occurred before the user program started. Cite the order of exec, open, and reap for the failing child. Which value identifies the failed operation?

**Submit** a two-row comparison with the child PIDs, open outcomes, read lengths, and exit statuses. Trace values are unsigned decimal, so interpret a failed result as a signed 32-bit integer.

[Back to Lab 2](<../Lab 02.md>) · [Exercise index](README.md) · [Lab index](../README.md)
