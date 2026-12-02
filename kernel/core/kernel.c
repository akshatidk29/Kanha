#include "drivers/vga.h"
#include "drivers/serial.h"
#include "drivers/stdin.h"
#include "drivers/keyboard.h"
#include "interrupts/idt.h"
#include "hardware/io.h"
#include "hardware/pic.h"
#include "hardware/timer.h"
#include "hardware/tss.h"
#include "boot/e820.h"
#include "mm/pmm.h"
#include "mm/paging.h"
#include "mm/addressSpace.h"
#include "mm/memLayout.h"
#include "mm/heap.h"
#include "lib/kprintf.h"
#include "task/lock.h"
#include "task/thread.h"
#include "task/scheduler.h"
#include "task/process.h"
#include "fs/vfs.h"
#include "drivers/ata.h"
#include "fs/bcache.h"
#include "fs/ext2.h"
#include "lib/string.h"
#include "core/trace.h"

volatile uint32_t ticks;
static int serialAvailable;

int globalCounter = 0;
struct SpinLock lock;

extern void enableInterrupts(void);
extern void jumpToUserMode(uint32_t, uint32_t);

void kernelPanic(char* msg){
    
    __asm__ volatile("cli");
    if (msg)
        vgaWrite(msg);
    vgaWrite("\nCPU PANIC\n");

    if (serialAvailable) {
        serialWriteString(msg);
        serialWriteString("CPU PANIC\n");
    }
    while(1){
        __asm__ volatile("hlt");
    }
}

void kernelMain(struct BootInfo *bootInfo){
    ticks = 0;

    vgaInitialize();           // Initialize VGA
    idtInitialize();           // Initialize IDT
    picInitialize();           // Initialize PIC
    pitInitialize(1000);       // Initialize PIT with 1KHz frequency
    serialAvailable = (serialInitialize() == 0);
    LAB_TRACE("kernel-entry", "e820-count", bootInfo->e820Count, "e820-address", bootInfo->e820Address);
    stdinInitialize();
    keyboardInitialize();
    pmmInitialize(bootInfo);
    
    if(pagingInitialize() != 0)
        kernelPanic("Paging Initialization Failed\n");
    
    pagingEnable(getKernelPageDirectory());
    
    if(heapInitialize() != 0)
        kernelPanic("Heap Initialization Failed\n");

    uint32_t currentEsp;
    __asm__ volatile("mov %%esp, %0" : "=r"(currentEsp));
    
    tssInitialize(0x10, currentEsp);

    picClearMask(0);          // Unmask Timer
    picClearMask(1);          // Unmask Keyboard
    picClearMask(4);          // Unmask Serial
    enableInterrupts();
    schedulerInitialize();

    // Initialize ATA, Buffer Cache, and Mount ext2 root filesystem
    ataInitialize();
    bcacheInitialize();
    if (ext2Mount(ATA_DRIVE_SLAVE) != 0)
        kernelPanic("Root filesystem mount failed\n");
    LAB_TRACE("root-mounted", "drive", ATA_DRIVE_SLAVE, "inode", 2);

    // Launch Shell
    struct VfsNode *shell = vfsOpen("/bin/shell");
    if (!shell)
        kernelPanic("Cannot open /bin/shell\n");

    uint8_t *code = kMalloc(shell->size);
    if (!code)
        kernelPanic("Cannot allocate memory for /bin/shell\n");

    struct Process *shellProcess = NULL;
    if (vfsRead(shell, 0, code, shell->size) == (int)shell->size)
        shellProcess = processCreate(code, shell->size);
    kFree(code);
    if (!shellProcess)
        kernelPanic("Cannot load /bin/shell\n");

    while (1) {
        __asm__ volatile("hlt");
    }
}