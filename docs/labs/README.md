# From boot sector to persistent file

Kanha is a 32-bit x86 teaching kernel. The ten labs follow one QEMU guest from BIOS boot through processes, memory, scheduling, pipes, and persistent storage. You should be able to read C and be familiar with registers, virtual addresses, and basic command-line tools.

1. [Boot and paging](<Lab 01.md>) follows the BIOS handoff, protected mode, and the higher-half mapping.
2. [Processes and system calls](<Lab 02.md>) follows the shell and a child running `cat`.
3. [Process address spaces and page faults](<Lab 03.md>) compares the parent's and child's page tables and explains a user-mode fault.
4. [Eager and demand-zero allocation](<Lab 04.md>) compares resident frames and recoverable faults for sparse and full access patterns.
5. [Timer interrupts and scheduling](<Lab 05.md>) compares voluntary yielding with timer-driven preemption.
6. [Compare scheduling policies](<Lab 06.md>) runs the same workload under round robin and first-come, first-served, then adds a policy using the shared interface.
7. [Pipes and synchronization](<Lab 07.md>) traces empty and full buffer waits, wakeups, descriptor closure, and EOF.
8. [Persistent storage](<Lab 08.md>) follows an ext2 write, checks the disk image, and reads the file after reboot.
9. [Compare ext2 and RAMFS](<Lab 09.md>) uses the same file commands under both backends and checks which bytes survive reboot.
10. [Block devices and cache policies](<Lab 10.md>) replays the same block requests under LRU and FIFO and traces a cold and warm ext2 read.

The sequence groups related work. Labs 1–4 cover boot, processes, and memory. Labs 5–7 cover timing, scheduling, and communication. Labs 8–10 cover persistence, filesystem adapters, and block caching. For a shorter boot-to-disk walkthrough, use Labs 1, 2, 3, 5, and 8.

Each lab links to one [standalone exercise](exercises/README.md). The [instructor guide](<Instructor Guide.md>) has preparation steps and answer criteria. [Exercise 8 · The disappearing file](<exercises/Exercise 08.md>) uses QEMU recordings and stopped ext2 images to investigate a failed lookup after reboot.

## Setup

Use a Linux host with an x86-capable GCC and binutils, 32-bit build support, NASM, CMake ≥ 3.20, Python ≥ 3.10, e2fsprogs, QEMU for i386, and GDB. On Debian or Ubuntu, install the lab dependencies.

```sh
sudo apt-get install build-essential gcc-multilib binutils nasm cmake python3 e2fsprogs qemu-system-x86 gdb
```

Run these commands from the repository root.

```sh
cmake -S . -B build/labs -DKANHA_TEACHING=ON
cmake --build build/labs --parallel --target lab-check
```

The check starts a paused QEMU guest, verifies the four GDB boot checkpoints, writes and reads a file, checks a deliberate user-mode page fault, and boots with the same and a fresh ext2 image. It also checks shell input limits, fills a directory, and verifies the stopped image with `e2fsck`. Look in `build/labs/lab-check/` for `boot.gdb.log`, the raw console transcripts, the kernel traces, and QEMU diagnostics. Each check uses its own temporary writable image. The automated check verifies the shared setup. Use the lab submissions and rubric to check student reasoning.

## Run the lab guest

```sh
cmake --build build/labs --target lab-run
```

Type guest commands at the `Kanha OS:/$` prompt. To shut down QEMU, press **Ctrl+A**, release both keys, and press **X**. Launch `lab-run` again to reboot the guest with the same disk.

| File in `build/labs/` | Purpose |
| --- | --- |
| `kanha.img` | BIOS boot image containing the boot sector, a custom header, and the kernel |
| `lab-seed.img` | Template ext2 image containing the user programs in `/bin` |
| `lab-root.img` | Writable ext2 image for `lab-run` and `lab-debug` |
| `lab-trace.log` | Events from the most recent interactive launch |

`lab-reset` replaces the writable image with a copy of the template. Stop the guest first and save any files or trace logs you need. A build updates the template when a user program changes. Run `lab-reset` to pick up the new program in the interactive guest.

```sh
cmake --build build/labs --target lab-reset
```

## Read a trace

The trace is written to QEMU's debug console, separate from the interactive serial console. Each record has a sequence number, an event name, a process ID, and two named fields. Values are unsigned decimal. PID 0 identifies kernel context. Sequence numbers restart at boot and show event order. Tracing changes timing, so use the log to reason about order and state.

```sh
tail -n 30 build/labs/lab-trace.log
```

If QEMU is paused with no shell prompt, check whether you launched `lab-debug`. Connect GDB and continue the guest as described in [Lab 1](<Lab 01.md>). If you cannot see build or startup failures, inspect the corresponding `.qemu` and `.console` files in the automated check output.

## Further reading

- [Intel Software Developer’s Manual, Volume 3A](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) for protected mode, paging, and interrupts.
- [MIT Operating System Engineering course schedule and xv6 book](https://pdos.csail.mit.edu/6.S081/2026/schedule.html) for a comparable teaching kernel and readings on processes, virtual memory, and scheduling. Its current xv6 materials use RISC-V.
- [Linux kernel ext2 documentation](https://www.kernel.org/doc/html/latest/filesystems/ext2.html) for inode layout, directory entries, and block pointers.
