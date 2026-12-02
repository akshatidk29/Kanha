# From boot sector to persistent file

Kanha is a small 32-bit x86 teaching kernel. These three labs follow one QEMU guest from its BIOS boot sector through the launch of a user program and the storage of a file. You should be able to read C and be familiar with registers, virtual addresses, and basic command-line tools. The labs introduce the x86 details as needed.

1. [Boot and paging](Lab 01.md) follows changes to execution mode and the address space.
2. [Processes and system calls](Lab 02.md) follows the shell and a child running `cat`.
3. [Persistent storage](Lab 03.md) follows a file write through ext2 and reads it after reboot.

The [instructor guide](Instructor Guide.md) has preparation steps, expected observations.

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

The check starts a paused QEMU guest, verifies the four GDB boot checkpoints, writes and reads a file, checks a deliberate user-mode page fault, and boots with the same and a fresh ext2 image. Look in `build/labs/lab-check/` for `boot.gdb.log`, the raw console transcripts, the kernel traces, and QEMU diagnostics. Each check uses its own temporary writable image.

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

If QEMU is paused with no shell prompt, check whether you launched `lab-debug`. Connect GDB and continue the guest as described in [lab 1](Lab 01.md). If you cannot see build or startup failures, inspect the corresponding `.qemu` and `.console` files in the automated check output.
