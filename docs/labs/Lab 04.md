# Lab 4 · Eager and demand-zero allocation

In [Lab 3](<Lab 03.md>), a missing mapping outside a valid region caused a process to exit. This lab compares two ways to back a valid anonymous region with physical frames.

**Practice.** [Exercise 4 · Same virtual address, private bytes](<exercises/Exercise 04.md>)

## Part A · Predict and run

Read [vm-demo.c](../../user/bin/vm-demo.c). The program reserves 16 pages at `0x00900000`. In sparse mode it accesses pages 0, 7, and 15. In full mode it accesses every page. The first access to page 7 is a store. The first access to each other page is a load. The program checks zero fill and reads back its writes.

**Predict.** How many frames will back the region immediately after reservation, after the sparse access, and after the full access under each policy? Which first accesses should cause page faults?

From the repository root, run both teaching builds.

```sh
cmake -S . -B build/vm-eager -DKANHA_TEACHING=ON -DKANHA_VM_POLICY=eager
cmake --build build/vm-eager --parallel --target lab-vm
cmake -S . -B build/vm-demand-zero -DKANHA_TEACHING=ON -DKANHA_VM_POLICY=demand-zero
cmake --build build/vm-demand-zero --parallel --target lab-vm
```

Each build saves `summary.txt`, `memory.console`, and `memory.trace` under `lab-vm/`. The counts come from the process's page-table entries for this region. They cover data frames in that region. The stack, code, and page-table frames are outside the measurement.

## Part B · Explain which faults can recover

```sh
awk '$2 ~ /^(anon-(reserve|map|fault)|user-page-fault|process-reaped)$/' \
    build/vm-demand-zero/lab-vm/memory.trace
```

Match each `anon-reserve` to the corresponding `anon-map` records by PID. An address on `anon-map` identifies the start of a page. Its `reason` is 0 for an eager mapping, 1 for a user fault, or 2 when preparing a syscall buffer. On `anon-fault`, the address is the exact address that triggered the fault. Decode error codes 4 and 6 to distinguish the first load and the first store. Then find the later access outside the one-page reservation and trace it to the child's exit status 139. The shell continues running.

Read [the page-fault handler](../../kernel/arch/x86/interrupts/exception.c) and [anonymous allocation](../../kernel/mm/anonymous.c). Explain how the kernel confirms the fault is in the reserved range, zeroes a frame, installs the mapping, and retries the instruction on return from the handler.

## Part C · Predict what fork inherits

Suppose the sparse workload calls `fork()` immediately after touching three pages. Predict how many frames back the child's region in each profile. In Kanha, the child inherits the reservation and receives private copies of the pages that were present. In the demand-zero profile, an untouched page stays unbacked until the child accesses it. Describe a test in which the child writes a different byte to an inherited page and the parent checks its own value after waiting.

**Submit** a table of resident-frame counts for both workloads and both policies, one annotated recoverable page fault, and the trace evidence that the invalid access terminated only the child.

[Previous lab](<Lab 03.md>) · [Lab index](README.md) · [Next lab](<Lab 05.md>)
