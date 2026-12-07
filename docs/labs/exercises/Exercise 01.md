# Exercise 1 · The disappearing low alias

Complete [Lab 1](<../Lab 01.md>) before starting.

The bootloader writes boot information at physical address `0x7400`. The C entry receives the pointer `0xc0007400`. A reviewer suspects that the kernel lost access to the map. Use the page directory and the contents of the boot-information structure to decide what happened.

## Collect the evidence

Run the four GDB checkpoints from Lab 1 in a fresh `lab-debug` session. Save the `higher-half` and `kernel-entry` lines. At the final breakpoint also run `p/x $cr3` and `x/2wx $boot_info` before detaching.

For `0x00007400` and `0xc0007400`, find the page-directory index, check the entry's Present and Page Size bits, and combine the 4 MiB page base with the virtual offset when the entry permits translation. Record an absent mapping directly from its entry.

## Investigate

1. At which checkpoint were both translations possible? Which PDE bit justifies each answer?
2. What physical address does the C boot-information pointer reach at `kernelMain`? Verify the count in that structure against the earlier E820 checkpoint.
3. What would the kernel lose if it cleared the low PDE before switching execution to the high address?

**Submit** a before-and-after table with CR3, PDE 0, PDE 768, and the two translation results. Cite one E820 value as an independent check that the high translation still reaches the same data.

[Back to Lab 1](<../Lab 01.md>) · [Exercise index](README.md) · [Lab index](../README.md)
