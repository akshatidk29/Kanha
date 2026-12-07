# Instructor guide

The module is intended for an operating systems course with prior exposure to C and basic computer architecture. Work through Labs 1–4 for boot, processes, and memory, Labs 5–7 for timing and IPC, and Labs 8–10 for storage. A shorter boot-to-disk route uses Labs 1, 2, 3, 5, and 8.

## Preparation

1. Distribute a common repository snapshot and the [student setup page](README.md). Use separate working copies or build directories. Each student should be able to run `lab-check` before the first session.
2. Run `lab-check` on the same host environment students will use. Keep a copy of `boot.gdb.log`, `first-boot.trace`, `same-disk.trace`, and `fresh-disk.trace` as an instructor reference. The scripts check guest behavior, trace order, and ext2 integrity. See `e2fsck.log` for the stopped-image check. The student explanations still need review.
3. Start each lab from the common snapshot for comparable logs, or have students retain their previous changes and note what they changed. The guided parts fit a first pass through the sequence. Assign the later investigations when students have time to modify and rerun the guest. Ask students to save the writable image or traces before using `lab-reset`.

The local reference run used GCC 11.4, NASM 2.15, QEMU 6.2, and GDB 12.1. GDB uses a Unix socket in the lab directory for interactive runs. A sandbox that blocks local socket binding will prevent `lab-debug` and the boot check from starting.

## Expected observations and rubric

Score each lab out of four. Give one point each for a reasoned prediction, relevant evidence, a causal explanation, and an application to the follow-up task. A student can revise an incorrect prediction in light of the evidence. Use the evidence below to anchor feedback.

| Lab | Expected evidence | What the explanation should connect |
| --- | --- | --- |
| [1 · Boot and paging](<Lab 01.md>) | Four checkpoints, one decoded E820 entry, the address calculation, and the `paging-ready` event. | Protected mode and paging are enabled at different points. At the higher-half jump both aliases exist. By `kernelMain` the low alias is gone, and the virtual boot-information pointer still reaches physical `0x7400`. The later trace records the permanent page directory and 512 MiB direct map. |
| [2 · Processes and system calls](<Lab 02.md>) | Parent and child PIDs, two legal event orders, and read results for both buffer sizes. | The child can run before the parent returns from `fork`. A successful reap still follows exit. With the 10-byte fixture, the original buffer gives `10, 0`. The smaller buffer gives `8, 2, 0`. The output is the same. |
| [3 · Process address spaces and page faults](<Lab 03.md>) | Two CR3 values, two page walks for `0x00800000`, the shared higher-half entry, and a fault/exit/reap sequence. | The same user stack address translates to different frames in parent and child. Both page directories contain the kernel mapping. Error `4` describes a user-mode read of a non-present page at address zero. The affected child is reaped with status 139 and the shell continues. |
| [4 · Eager and demand-zero allocation](<Lab 04.md>) | Four resident-frame comparisons and trace excerpts for a recovered fault and a terminated child. | Eager maps all 16 frames during reservation. Demand-zero starts with 0 and reaches 3 or 16 depending on the workload. Error codes 4 and 6 identify non-present user reads and writes. The reserved range determines which faults can be resolved. |
| [5 · Timer interrupts and scheduling](<Lab 05.md>) | Output from both workload variants, a timer-driven switch, and the timing and trace results for both sleep requests. | The quantum determines when a periodic scheduling decision is made. A decision may find no runnable successor. Match sleep, wake, and resume by TID. Wake marks readiness and resume marks when execution continues. The elapsed command time also includes starting and reaping the child. |
| [6 · Compare scheduling policies](<Lab 06.md>) | Two summaries, CPU-B's first dispatch, and the sleeper's wake and resume ticks. | RR can dispatch CPU-B while CPU-A still has CPU work. FCFS keeps CPU-A running until it reaches its wait call. The interrupt wakes the sleeper under both policies. FIFO arrival order and the preemption rule explain the different waits. |
| [7 · Pipes and synchronization](<Lab 07.md>) | A trace of both blocked endpoints, their wakeups, last-writer EOF, and an early reader close. | The condition check and queue insertion run with interrupts disabled. A wake makes a thread runnable and it checks the condition again when dispatched. The reader drains any buffered bytes before EOF. A last-reader close wakes a blocked writer, which reports partial progress or failure. |
| [8 · Persistent storage](<Lab 08.md>) | Trace and `debugfs` agree on inode and data block. The same root image retains the file and a fresh image lacks it. | Directory entries connect names to inodes. The selected 1 KiB data block maps to two adjacent 512-byte sectors. A warm read can use the cache, and a global cache count includes data and metadata activity. |
| [9 · Compare ext2 and RAMFS](<Lab 09.md>) | Two summaries, a pre-reboot reopen in each profile, a matched ext2 block and ATA sector pair, and the RAMFS image comparison. | Mount resolution selects an adapter before lookup of the file. RAMFS supplies the same immediate reads and loses both the name and bytes on reboot. The ext2 copy survives on disk. Mounting RAMFS over an existing directory hides its contents from guest lookup. |
| [10 · Block devices and cache policies](<Lab 10.md>) | Predicted and observed outcomes of the final three requests, plus one cold and warm file read. | LRU evicts 65 after reusing block 64 and then hits on 64. FIFO evicts 64, so the last request misses and evicts 65. That extra miss reads two ATA sectors. The first ext2 read requests its two data sectors and the warm read uses the cached block. |

Accept run-specific PIDs, TIDs, E820 entries, inode and block numbers, and addresses. The processor can set accessed or dirty flags during a page walk, so compare frame fields separately from flags. Sequence numbers establish the order of recorded events within one boot. The automated check verifies the baseline guest. Assess the student experiments using their own submissions.

## Exercise answer checks

| Lab | Exercise | Evidence to accept |
| --- | --- | --- |
| 1 | [The disappearing low alias](<exercises/Exercise 01.md>) | At the high jump both aliases reach physical `0x7400`. By `kernelMain` PDE 0 is absent and the high alias still reaches the same boot information. |
| 2 | [Two launches, two outcomes](<exercises/Exercise 02.md>) | Both children can enter `exec` successfully. The missing pathname fails at open and exits 1. The 10-byte fixture reads `10, 0` and exits 0. |
| 3 | [One valid address and one invalid address](<exercises/Exercise 03.md>) | The stack entry is present and user-accessible. Address 0 has no usable mapping. Error 4 decodes to non-present, read, user. The shell reaps the child with status 139. |
| 4 | [Same virtual address, private bytes](<exercises/Exercise 04.md>) | Eager child `4 → 4` and parent 4. Demand-zero child `2 → 3` and parent 2. Child page 0 is 99 and parent page 0 is 11. The child faults on page 1 only in demand-zero. |
| 5 | [Separate sleep time from ready time](<exercises/Exercise 05.md>) | The sleep-to-wake interval is 50 ticks for this workload. Ready wait is nonnegative and run-dependent. Fork, loading, or reaping contribute to command elapsed time. |
| 6 | [Identify the scheduler from its decisions](<exercises/Exercise 06.md>) | RR uses a quantum event to hand off before CPU-A waits. FCFS first dispatches CPU-B after CPU-A enters its wait. Both profiles wake the sleeper. |
| 7 | [Who still holds the write end?](<exercises/Exercise 07.md>) | One byte reaches the reader. Closing stdout leaves the duplicate writer open. The final duplicate close brings writers to zero, wakes the reader, and leads to EOF. |
| 8 | [The disappearing file](<exercises/Exercise 08.md>) | The successful reboot controls for a working startup with the recorded disk. Case A matches the factory image. Case B retains the original payload by inode number but has lost the directory entry. The replacement control changes the length from 7 to 2 bytes and reads back `x` plus a newline after reboot. |
| 9 | [Hide an ext2 file without removing it](<exercises/Exercise 09.md>) | The stopped image exposes the same payload as the ext2 boot. RAMFS hides the ext2 directory during its boot. This distinguishes a mount from the two missing-path cases. |
| 10 | [Find a workload where FIFO wins](<exercises/Exercise 10.md>) | Final requests `64, 96, 65` give LRU hit/miss/miss with victims 65 and 66. FIFO gives hit/miss/hit with victim 64. Totals are 68 ATA sector reads for LRU and 66 for FIFO. |

## Discussion

Ask students to explain what would happen if they copied only `kanha.img` to a new QEMU working directory, then added a fresh copy of the ext2 template. A strong answer distinguishes the kernel boot, the shell binary supplied by the root image, and files written to the old root image. To assess transfer, have them back up the writable image, reset it, and then restore it with QEMU stopped. Ask them to predict all three outcomes before running the guest.

In Lab 5, if the CPU loop finishes before a useful timer-driven handoff, increase the same work bound in both variants. Save each trace before launching QEMU again.

## Preparing Exercise 8

Generate the evidence for [The disappearing file](<exercises/Exercise 08.md>) with `lab-exercise` and share the recording directory. The case boots are real QEMU runs. Their disk states were prepared between boots. One case uses a fresh copy of the factory disk. The other uses a copy of the saved disk with the `/note` directory entry removed using `debugfs unlink`, leaving the inode and bytes in place. This reproduces a metadata symptom from the original incident. The current ATA driver runs throughout the capture.

**Answer key.** Case A's image matches the factory hash, while Case B retains the original bytes by inode number even though path lookup fails. The baseline control can open the file after a restart. Accept explanations that identify the differing root-disk state and separate observed evidence from an inference about how a write could fail. A missing directory entry alone cannot establish an ATA failure.

## Limits of this module

The labs use BIOS and QEMU's 32-bit x86 environment. Use the trace to establish the order of selected calls and disk activity. The generated ext2 image uses 1 KiB blocks. File writes support 12 direct data blocks, and new directory entries must fit in the first directory block. Use small files and directories. The `fault` example covers an ordinary user-mode page fault.
