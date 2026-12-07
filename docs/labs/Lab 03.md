# Lab 3 · Process address spaces and page faults

Lab 1 followed the kernel's bootstrap mappings. Lab 2 followed a child through `fork` and `exec`. In this lab, use that same process handoff to examine what Kanha keeps private and what it maps into every process.

**Practice.** [Exercise 3 · One valid address and one invalid address](<exercises/Exercise 03.md>)

**Predict.** When a child returns from `fork`, which addresses can have the same virtual value in both processes? Which physical frames should differ? Why can both processes still enter the same kernel code?

## Part A · Walk the parent and child page tables

Start `lab-debug` in one terminal and connect GDB from `build/labs` in a second terminal, as in [Lab 1](<Lab 01.md>). At the GDB prompt, load two hardware breakpoints and continue.

```gdb
thbreak *(unsigned int)&processFork
thbreak *(unsigned int)&forkReturn
continue
```

When the shell appears in the first terminal, run `help`. At `processFork`, the parent is still running in the kernel. Define this GDB command and run it against the user stack page.

```gdb
define walk_user_page
  set $va = (unsigned int)$arg0
  set $root = ((unsigned int)$cr3 & 0xfffff000)
  set $directory = (unsigned int *)(0xc0000000 + $root)
  set $pde = $directory[$va >> 22]
  if ($pde & 1) && !($pde & 0x80)
    set $table = (unsigned int *)(0xc0000000 + ($pde & 0xfffff000))
    set $pte = $table[($va >> 12) & 0x3ff]
    printf "cr3=%#x va=%#x pde=%#x pte=%#x", $root, $va, $pde, $pte
    if $pte & 1
      printf " pa=%#x", ($pte & 0xfffff000) | ($va & 0xfff)
    end
    printf "\n"
  else
    printf "Expected a present PDE pointing to a 4 KiB page table, got %#x\n", $pde
  end
end
walk_user_page 0x00800000
p/x $directory[768]
continue
```

At `forkReturn`, the scheduler has selected the child and loaded its CR3. Run `walk_user_page 0x00800000` and `p/x $directory[768]` again. Save both results. Compare the physical page-directory addresses, the stack translations, and the frame address in the higher-half entry. Mask the low flag bits before comparing frame addresses. Then run `detach` and `quit` so the guest can finish the command.

The walk uses the higher-half direct map to read the page tables. Lab 1's bootstrap used 4 MiB pages. Here the user addresses use a page directory, a page table, and a 4 KiB page offset. See [the paging implementation](../../kernel/mm/paging.c), [address-space creation](../../kernel/mm/addressSpace.c), and [the fork implementation](../../kernel/task/process.c).

## Part B · Explain a page fault

At the guest prompt, run `fault` followed by `pwd`. In a host terminal, inspect the relevant events.

```sh
awk '$2 ~ /^(user-page-fault|process-exit|process-reaped)$/' build/labs/lab-trace.log
```

Use the address and error code to decide whether the page was present, whether the operation was a read or a write, and which privilege level initiated it. Follow that PID through exit and reap, then use the console output to show that the shell continued. Read [the fault example](../../user/bin/fault.c) and [the page-fault handler](../../kernel/arch/x86/interrupts/exception.c).

**Stretch.** Repeat the walk in a new session for `0x00400000` (the program entry page). At which point would `exec` change the contents of the child's user code pages? Check [the exec implementation](../../kernel/task/process.c) before deciding whether it replaces the page directory as part of that operation.

**Submit** one parent/child comparison, a decoded fault error, and an explanation of how the high kernel mapping remains available while processes have separate user mappings.

[Previous lab](<Lab 02.md>) · [Lab index](README.md) · [Next lab](<Lab 04.md>)
