# Exercise 3 · One valid address and one invalid address

Complete [Lab 3](<../Lab 03.md>) before starting.

A child dies trying to read an address, and the shell works afterward. At the fault breakpoint, inspect a usable stack address and the failed address in the same address space. Reconstruct which access failed and which process the kernel stopped.

## Collect the evidence

Reuse `walk_user_page` from Part A. In a fresh `lab-debug` run, set `thbreak exceptionHandlerPageFault` before running `fault`. At the breakpoint, record `p/x faultAddress` and `p/x errorCode`. Run your walk for `0x00800000` and for the fault address. Detach and let the child finish, then run `pwd` at the guest prompt. Save the GDB output, console, and `build/labs/lab-trace.log` from this session.

## Investigate

1. Which PDE or PTE stops the faulting translation? Which entry permits the valid stack translation?
2. Decode the fault using the present, write, and user bits. Relate the result to the instruction in `fault.c`.
3. Use the process lifecycle from Lab 2 to connect the faulting PID to the shell’s reap and continued execution.

**Submit** both page walks, the three decoded bits, and the matching fault and reap records. A missing PDE is a valid walk result.

[Back to Lab 3](<../Lab 03.md>) · [Exercise index](README.md) · [Lab index](../README.md)
