# Instructor guide

The module is intended for an operating systems course with prior exposure to C and basic computer architecture. Students use one guest for three connected exercises and explain how control or data passes between layers.

## Preparation

1. Distribute a common repository snapshot and the [student setup page](README.md). Use separate working copies or build directories. Each student should be able to run `lab-check` before the first session.
2. Run `lab-check` on the same host environment students will use. Keep a copy of `boot.gdb.log`, `first-boot.trace`, `same-disk.trace`, and `fresh-disk.trace` as an instructor reference. The scripts check guest behavior and trace order. The student explanations still need review.
3. Start each lab from the common snapshot for comparable logs, or have students retain their previous changes and note what they changed. Ask students to save the writable image or traces before using `lab-reset`.

The local reference run used GCC 11.4, NASM 2.15, QEMU 6.2, and GDB 12.1. GDB uses a Unix socket in the lab directory for interactive runs. A sandbox that blocks local socket binding will prevent `lab-debug` and the boot check from starting.

## Expected observations and rubric

| Lab | Expected observations |
| --- | --- |
| [Boot and paging](Lab 01.md) | CR0.PE changes before the kernel bootstrap. CR0.PG is set before the higher-half entry. Both initial aliases are visible before the low one is removed. `kernelMain` receives a virtual pointer and CR3 contains a physical address. The added trace records the later page directory and the 512 MiB direct-map size. |
| [Processes and system calls](Lab 02.md) | The shell receives the child's PID. The child sees zero through `forkReturn`. The child keeps its PID when exec succeeds. After the child exits, the shell reaps it. For the 10-byte file, the original buffer gives `10, 0` from read. The 8-byte buffer gives `7, 3, 0`. |
| [Persistent storage](Lab 03.md) | The selected ext2 data block maps to two adjacent ATA sectors. A cache hit serves that block without ATA reads for it. The file is present after reusing the modified image and absent after resetting to the template. The counter includes hits for both data and metadata blocks. |

Accept run-specific values for PIDs, E820 entries, inode and block numbers, and registers whose values depend on the build. Sequence numbers establish order within a single boot. Exact interleaving can vary. The scripted checkpoints use x86 architectural bits and Kanha's fixed boot addresses for their checks.

## Discussion

Ask students to explain what would happen if they copied only `kanha.img` to a new QEMU working directory, then added a fresh copy of the ext2 template. A strong answer distinguishes the kernel boot, the shell binary supplied by the root image, and files written to the old root image. To assess transfer, have them back up the writable image, reset it, and then restore it with QEMU stopped. Ask them to predict all three outcomes before running the guest.

## Limits of this module

The labs use BIOS and QEMU's 32-bit x86 environment. Use the trace to establish the order of selected calls and disk activity. The generated ext2 image uses 1 KiB blocks, and the current write implementation only handles the 12 direct data blocks. Use small files. The `fault` example covers an ordinary user-mode page fault.
