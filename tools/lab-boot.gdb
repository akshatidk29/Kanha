# Connect to the paused QEMU guest and load kernel.elf before sourcing this file.
set pagination off
set confirm off

thbreak *0x7c00
continue
printf "boot-sector pc=%#x cr0=%#x\n", $pc, $cr0
if ($pc != 0x7c00 || ($cr0 & 1) != 0)
    echo Expected the BIOS boot sector in real mode\n
    quit 1
end

# _start is reached after the bootloader's protected-mode far jumps.
thbreak *(unsigned int)&_start
continue
set $count = *(unsigned int *)0x7400
set $map = *(unsigned int *)0x7404
printf "protected-mode pc=%#x cs=%#x cr0=%#x e820-count=%u e820-address=%#x\n", $pc, $cs, $cr0, $count, $map
if ($pc != (unsigned int)&_start || ($cr0 & 0x80000001) != 1 || $cs != 8 || $count == 0 || $count > 32 || $map != 0x7000)
    echo Expected protected mode without paging and valid E820 handoff\n
    quit 1
end
x/6wx $map

thbreak *(unsigned int)&higherHalfEntry
continue
set $pd = (unsigned int *)&bootstrapPageDirectory
printf "higher-half pc=%#x cr0=%#x cr3=%#x pde0=%#x pde768=%#x\n", $pc, $cr0, $cr3, $pd[0], $pd[768]
if ($pc != (unsigned int)&higherHalfEntry || ($cr0 & 0x80000000) == 0 || $cr3 != (unsigned int)$pd || ($pd[0] & 0x83) != 0x83 || ($pd[768] & 0x83) != 0x83)
    echo Expected both bootstrap aliases with paging enabled\n
    quit 1
end

thbreak *(unsigned int)&kernelMain
continue
set $high_pd = (unsigned int *)((unsigned int)$pd + 0xc0000000)
set $boot_info = *(unsigned int *)($esp + 4)
printf "kernel-entry pc=%#x pde0=%#x pde768=%#x boot-info=%#x\n", $pc, $high_pd[0], $high_pd[768], $boot_info
if ($pc != (unsigned int)&kernelMain || $high_pd[0] != 0 || ($high_pd[768] & 0x83) != 0x83 || $boot_info != 0xc0007400)
    echo Expected only the higher-half mapping and the BootInfo virtual pointer\n
    quit 1
end
echo Kanha boot checkpoints passed\n
