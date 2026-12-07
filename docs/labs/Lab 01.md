# Lab 1 · Boot and paging

Follow control from the BIOS to the boot sector, then from the bootloader to the kernel. You will see a change in CPU mode, a change in address translation, and the handoff of the BIOS memory map.

**Practice.** [Exercise 1 · The disappearing low alias](<exercises/Exercise 01.md>)

**Predict.** When the kernel jumps to its higher-half entry, can the same physical memory also still be reached through its original low address? What would happen if the kernel removed the low mapping before jumping?

## Part A · Observe the four checkpoints

In a first terminal, start the guest from the repository root.

```sh
cmake --build build/labs --target lab-debug
```

In a second terminal, open GDB from the build directory.

```sh
cd build/labs
gdb -nx kernel.elf
```

Connect and load the checkpoints at the GDB prompt.

```gdb
target remote ./lab-gdb.sock
source ../../tools/lab-boot.gdb
```

If you built in a different directory, use the path to `tools/lab-boot.gdb` relative to that directory or an absolute path. The script prints real register and memory values and stops at the start of `kernelMain`.

| Checkpoint | What to look at |
| --- | --- |
| Boot sector at `0x7c00` | CR0.PE is clear. The BIOS has transferred control to 16-bit boot code. |
| Kernel bootstrap at `_start` (`0x10000`) | CR0.PE is set and CR0.PG is clear. CS is `0x08`. The boot information at physical `0x7400` gives the count and physical address of the BIOS E820 entries. |
| `higherHalfEntry` | CR0.PG is set. CR3 holds the physical address of the bootstrap page directory. Entries 0 and 768 map physical address 0 at virtual addresses `0x00000000` and `0xc0000000`, respectively. |
| `kernelMain` | Entry 0 is clear. Entry 768 still maps the higher half. The first argument is `0xc0007400`, a virtual address that reaches the boot information. |

At the E820 checkpoint, the script dumps the first 24-byte entry as six 32-bit words. Use [the E820 struct](../../kernel/arch/x86/boot/e820.h) to interpret its base, length, and type. At the final breakpoint, leave QEMU paused while you inspect the boot-information pointer below.

Read [the boot sector](../../boot/boot.asm), [the kernel bootstrap](../../kernel/arch/x86/boot/start.asm), and [the linker script](../../linker/linker.ld) alongside the output.

Before detaching, predict the physical address represented by the boot-information pointer `$boot_info`. Compare the count in `$boot_info` with the count printed at `_start`. Use `x/2wx $boot_info` and `p/x $high_pd[0]` to confirm the high alias still reaches the boot information while the first low entry is clear. Run `detach` and `quit` in GDB to let Kanha boot to the shell. Quit QEMU using **Ctrl+A**, then **X**.

## Part B · Trace the permanent mapping

Find the call to `pagingEnable` in [kernel startup](../../kernel/core/kernel.c). Immediately after it, add a `LAB_TRACE` event named `paging-ready` that records `getKernelPageDirectory()` and `KERNEL_DIRECT_MAP_SIZE`. Rebuild and run the guest. Record the event in `lab-trace.log` and compare its page-directory address with CR3 at the earlier GDB checkpoint. Explain why the memory map pointer handed to C is virtual while CR3 takes a physical address.

**Submit** a decoded E820 entry, the alias calculation, and the added trace record. Explain when the low mapping was needed and what changed when Kanha installed the permanent page directory.

[Lab index](README.md) · [Next lab](<Lab 02.md>)
