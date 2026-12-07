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
#include "fs/ramfs.h"
#include "lib/string.h"
#include "core/trace.h"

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

static void mountWork(void) {
    struct VfsNode *work = vfsCreate("/work", DIR);
#ifdef KANHA_WORK_RAMFS
    if (!work || vfsMountAt(work, ramfsMount()) != 0)
        kernelPanic("Cannot mount RAMFS at /work\n");
    LAB_TRACE("work-mounted", "backend", 1, "persistent", 0);
#else
    if (!work) {
        kprintf("Cannot prepare /work\n");
        return;
    }
    LAB_TRACE("work-mounted", "backend", 0, "persistent", 1);
#endif
}

void kernelMain(struct BootInfo *bootInfo){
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

    schedulerInitialize();
    picClearMask(0);          // Unmask Timer
    picClearMask(1);          // Unmask Keyboard
    picClearMask(4);          // Unmask Serial
    enableInterrupts();

    // Initialize ATA, Buffer Cache, and Mount ext2 root filesystem
    ataInitialize();
    bcacheInitialize();
    const struct BlockDevice *rootDevice = ataBlockDevice(ATA_DRIVE_SLAVE);
#ifdef KANHA_CACHE_DEMO
    if (bcacheRunDemo(rootDevice) != 0)
        kernelPanic("Cache demonstration failed\n");
    bcacheInitialize();
#endif
    if (vfsSetRoot(ext2Mount(rootDevice)) != 0)
        kernelPanic("Root filesystem mount failed\n");
    LAB_TRACE("root-mounted", "drive", rootDevice->id, "inode", 2);
    mountWork();

    // Launch Shell
    if (!processSpawn("/bin/shell"))
        kernelPanic("Cannot load /bin/shell\n");

    while (1) {
        processReapOrphans();
        __asm__ volatile("hlt");
    }
}
