# Kanha

Kanha is a 32-bit x86 monolithic operating system kernel written from scratch in C and NASM, inspired by xv6. It implements a higher-half kernel, virtual memory paging, preemptive multitasking, a virtual filesystem, and POSIX-style process management.

## Features

### Architecture and Booting
* Target architecture: 32-bit x86.
* Custom two-stage bootloader with BIOS E820 memory map parsing.
* Higher-half kernel mapped at `0xC0000000` (3 GB user / 1 GB kernel split).
* 512 MB physical memory mapped into the kernel address space.
* Interrupt handling via custom IDT, PIC, and PIT timer.
* Ring 3 to Ring 0 privilege level transitions.

<br>
<p>
  <img src="docs/Architecture.png" alt="Kanha OS Architecture" width="65%" />
</p>
<br>

### Memory Management
* **Physical Memory Manager (PMM)**: Bitmap allocator tracking available physical frames.
* **Virtual Memory**: Two-level paging (Page Directory and Page Tables) providing private address spaces for each process.
* **Kernel Heap**: Dynamic allocator (`kMalloc`, `kFree`) supporting block splitting and coalescing.
* **Anonymous memory** uses one reservation of up to 64 pages per process. Eager allocation is the default. Select demand-zero with `-DKANHA_VM_POLICY=demand-zero`.

<br>
<p>
  <img src="docs/Virtual%20Memory%20Layout.png" alt="Virtual Memory Layout" width="40%" />
</p>
<br>

### Tasking and Scheduling
* **Scheduler policies**: Round robin with timer preemption by default, or non-preemptive first-come, first-served with `-DKANHA_SCHEDULER=fcfs`.
* **Kernel Threads**: Primary execution units with private kernel stacks and cooperative/preemptive context switching.
* **Process Model**: Each process contains an address space, PID, and a list of threads.
* **POSIX Process Primitives**:
  * `fork()`: Duplicates caller address space and registers for child execution.
  * `exec()`: Replaces process image, copies arguments into kernel memory, and builds user stack with `argc` and `argv`.
  * `waitpid()`: Blocks until child process terminates, retrieves exit code, and reaps memory.
* Process termination exits all sibling threads.

### Storage and Filesystem
* **ATA PIO Driver**: PIO IDE driver on Primary ATA bus.
* **Block Buffer Cache**: Write-through cache over a 1 KiB block-device interface. LRU is the default, with FIFO selectable via `-DKANHA_CACHE_POLICY=fifo`.
* **Virtual File System (VFS)**: Shared path lookup, a directory tree, mount points, and filesystem operations.
* **ext2 Filesystem**: Full persistent on-disk ext2 driver.
* **RAMFS**: Volatile in-memory files and directories at `/work` with `-DKANHA_WORK_FS=ramfs`. The default `ext2` profile keeps `/work` on disk.

### System Calls
* `SYS_EXIT`    : Terminate process/thread and return status code.
* `SYS_WRITE`   : Output to VGA console, COM1 serial port, or open file descriptor.
* `SYS_YIELD`   : Cooperative CPU yield.
* `SYS_SLEEP`   : Sleep for a given duration in milliseconds.
* `SYS_READ`    : Read input from keyboard / stdin buffer or open file descriptor.
* `SYS_SPAWN`   : Direct binary spawn.
* `SYS_READDIR` : List directory entries.
* `SYS_FORK`    : Clone process.
* `SYS_EXEC`    : Execute program with arguments.
* `SYS_WAITPID` : Wait for child process termination and reap resources.
* `SYS_OPEN`    : Open or create a file with access flags.
* `SYS_CLOSE`   : Close an open file descriptor.
* `SYS_MKDIR`   : Create a new directory.
* `SYS_GETCWD`  : Get current process working directory.
* `SYS_CHDIR`   : Change current process working directory.
* `SYS_TIMER_TICKS`: Read the guest PIT tick count and nominal tick rate.
* `SYS_ANON_RESERVE`, `SYS_ANON_RESIDENT`, and `SYS_ANON_RELEASE` reserve, measure, and release anonymous memory.
* `SYS_PIPE` creates a 256-byte pipe and returns the read and write descriptors.
* `SYS_DUP2` copies a descriptor into a specified slot for redirection.

### User Space
* Custom C runtime startup passing `argc` and `argv` to `main(int argc, char **argv)`.
* User-level library.
* Standard file descriptor table per process.
* Included binaries:
  * `/bin/shell`: Interactive shell with argument parsing and two-command pipelines.
  * `/bin/ls`: Directory listing utility supporting path arguments.
  * `/bin/cat`: Print contents of a file to stdout.
  * `/bin/touch`: Create an empty file.
  * `/bin/mkdir`: Create a directory.
  * `/bin/writefile`: Write text arguments to a file.
  * `/bin/time`: Run a command and report its elapsed guest ticks and exit status.
  * `/bin/hello`: Simple test binary.
  * `/bin/help`: Display available commands.

<br>
<p>
  <img src="docs/Shell.png" alt="Kanha OS Interactive Shell" width="100%" />
</p>
<br>

## Teaching Labs

The [five teaching labs](docs/labs/README.md) follow Kanha in QEMU from BIOS boot through processes, virtual memory, timer-driven scheduling, and ext2 persistence. They include an optional teaching build, GDB and trace exercises, and an [instructor guide](<docs/labs/Instructor Guide.md>).

The [disappearing file exercise](docs/labs/Exercise.md) uses reproducible QEMU recordings and ext2 images to investigate two cases with the same shell error.

[Lab 6](<docs/labs/Lab 06.md>) uses `lab-schedule` to run the same workload under both policies and measure response time and the sleeper's wait for the CPU.

[Lab 7](<docs/labs/Lab 07.md>) uses `lab-filesystem` to run the same file commands on ext2 and RAMFS and compare what survives reboot.

[Lab 8](<docs/labs/Lab 08.md>) uses `lab-cache` to compare LRU and FIFO on the same requests and trace an ext2 read to ATA sectors.

[Lab 9](<docs/labs/Lab 09.md>) uses `lab-vm` to compare eager and demand-zero allocation on the same anonymous region.

[Lab 10](<docs/labs/Lab 10.md>) uses `lab-ipc` to trace blocking and wakeups in a two-command shell pipeline.

## Building and Running

### Prerequisites
* `gcc-multilib`
* `nasm`
* `cmake`
* `python3`
* `e2fsprogs` (`mke2fs`, `debugfs`)
* `qemu-system-i386`

### Build
```bash
cmake -B build
cmake --build build
```

### Run
```bash
cmake --build build --target run
```
Or in terminal mode:
```bash
cmake --build build --target run-nox
```
Or directly with QEMU:
```bash
# GUI mode
qemu-system-i386 -m 512M -drive file=build/kanha.img,format=raw,index=0,media=disk -drive file=disk.img,format=raw,index=1,media=disk -serial stdio

# Terminal mode
clear && qemu-system-i386 -m 512M -drive file=build/kanha.img,format=raw,index=0,media=disk -drive file=disk.img,format=raw,index=1,media=disk -nographic -serial mon:stdio
```
