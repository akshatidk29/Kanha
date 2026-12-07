# Exercise 7 · Who still holds the write end?

Complete [Lab 7](<../Lab 07.md>) before starting.

A consumer reads the only byte it expects, then blocks while waiting for EOF. The producer already closed stdout. Reconstruct the live writer references and find the close that lets the consumer finish.

## Collect the evidence

Launch `lab-run` and run `pipe-demo hold | pipe-demo one`. The producer duplicates stdout to descriptor 15, closes stdout, writes one byte through descriptor 15, then sleeps before closing that duplicate. The consumer reads the byte and attempts a second read. In the same guest, run `pipe-demo empty | pipe-demo eof` as a control with no duplicate writer. Save the console and `build/ipc/lab-trace.log`.

## Investigate

1. Predict which close can deliver EOF. List the writer references held by the shell, the producer, and the consumer immediately after setup and after the producer closes stdout.
2. Match `pipe-read-block`, `pipe-close-write` with `remaining=0`, `pipe-read-wake`, and `pipe-eof` for one pipe ID. If the reader blocks before the first byte as well, distinguish the two waits.
3. Compare the blocked reads in both runs. Which close delivers EOF in the control? Use a scheduler dispatch for the consumer or its subsequent read to distinguish readiness from execution, as in Labs 5 and 6.

**Submit** a descriptor diagram and the ordered trace rows surrounding the second read, with the control pipe ID and its last-writer close. Explain why a redundant writer held by the parent would change the result.

[Back to Lab 7](<../Lab 07.md>) · [Exercise index](README.md) · [Lab index](../README.md)
