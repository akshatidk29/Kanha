#include "mm/anonymous.h"
#include "mm/addressSpace.h"
#include "mm/paging.h"
#include "mm/pmm.h"
#include "lib/string.h"
#include "core/trace.h"
#include "task/lock.h"

#define ANON_END (ANON_BASE + ANON_MAX_PAGES * PAGE_SIZE)

#ifdef KANHA_DEMAND_ZERO
static const int demandZero = 1;
#else
static const int demandZero = 0;
#endif

enum AnonymousReason {
    ANON_RESERVATION,
    ANON_USER_FAULT,
    ANON_SYSCALL_BUFFER,
};

static int mapAnonymousPage(struct AddressSpace *as, uint32_t address, uint32_t source) {
    uint32_t frame = pmmAllocateFrame();
    if (!frame)
        return -1;

    if (source)
        memcpy(PHYS_TO_VIRT(frame), PHYS_TO_VIRT(source), PAGE_SIZE);
    else
        memset(PHYS_TO_VIRT(frame), 0, PAGE_SIZE);

    if (addressSpaceMapPage(as, address, frame, PAGE_USER | PAGE_WRITABLE) != 0) {
        pmmDeallocateFrame(frame);
        return -1;
    }
    return 0;
}

static int ensureAnonymousPage(struct AddressSpace *as, uint32_t address, enum AnonymousReason reason) {
    uint32_t frame;
    if (addressSpaceGetPhysicalAddress(as, address, &frame) == 0)
        return 0;
    if (mapAnonymousPage(as, address, 0) != 0)
        return -1;
    LAB_TRACE("anon-map", "address", address, "reason", reason);
    return 0;
}

uint32_t anonymousResident(struct AddressSpace *as) {
    uint32_t flags = disableInterrupts();
    uint32_t count = 0;
    for (uint32_t i = 0; i < as->anonymousPages; i++) {
        uint32_t frame;
        if (addressSpaceGetPhysicalAddress(as, ANON_BASE + i * PAGE_SIZE, &frame) == 0)
            count++;
    }
    restoreInterrupts(flags);
    return count;
}

void anonymousRelease(struct AddressSpace *as) {
    uint32_t flags = disableInterrupts();
#ifdef KANHA_TEACHING
    uint32_t freeBefore = pmmFreeFramesCount();
    uint32_t resident = anonymousResident(as);
#endif
    for (uint32_t i = 0; i < as->anonymousPages; i++) {
        uint32_t address = ANON_BASE + i * PAGE_SIZE;
        uint32_t frame;
        if (addressSpaceGetPhysicalAddress(as, address, &frame) == 0) {
            addressSpaceUnMapPage(as, address);
            pmmDeallocateFrame(frame);
        }
    }
    if (as->anonymousPages)
        LAB_TRACE("anon-release", "resident", resident, "freed", pmmFreeFramesCount() - freeBefore);
    as->anonymousPages = 0;
    restoreInterrupts(flags);
}

uint32_t anonymousReserve(struct AddressSpace *as, uint32_t pages) {
    if (pages == 0 || pages > ANON_MAX_PAGES)
        return 0;

    uint32_t flags = disableInterrupts();
    if (as->anonymousPages != 0) {
        restoreInterrupts(flags);
        return 0;
    }

    as->anonymousPages = pages;
    if (!demandZero) {
        for (uint32_t i = 0; i < pages; i++) {
            if (ensureAnonymousPage(as, ANON_BASE + i * PAGE_SIZE, ANON_RESERVATION) != 0) {
                anonymousRelease(as);
                restoreInterrupts(flags);
                return 0;
            }
        }
    }
    LAB_TRACE("anon-reserve", "pages", pages, "resident", demandZero ? 0 : pages);
    restoreInterrupts(flags);
    return ANON_BASE;
}

int anonymousClone(struct AddressSpace *child, struct AddressSpace *parent) {
    uint32_t flags = disableInterrupts();
    child->anonymousPages = parent->anonymousPages;
    for (uint32_t i = 0; i < parent->anonymousPages; i++) {
        uint32_t address = ANON_BASE + i * PAGE_SIZE;
        uint32_t frame;
        if (addressSpaceGetPhysicalAddress(parent, address, &frame) == 0 &&
            mapAnonymousPage(child, address, frame) != 0) {
            anonymousRelease(child);
            restoreInterrupts(flags);
            return -1;
        }
    }
    restoreInterrupts(flags);
    return 0;
}

int anonymousHandleFault(struct AddressSpace *as, uint32_t address, uint32_t error) {
    // The x86 page-fault gate enters with interrupts disabled.
    if (!demandZero || address < ANON_BASE || address >= ANON_BASE + as->anonymousPages * PAGE_SIZE)
        return -1;

    uint32_t page = address & ~(PAGE_SIZE - 1);
    if (ensureAnonymousPage(as, page, ANON_USER_FAULT) != 0)
        return -1;
    LAB_TRACE("anon-fault", "address", address, "error", error);
    return 0;
}

// Check permissions on every page and materialize reserved anonymous pages.
int userPrepareRange(struct AddressSpace *as, const void *buffer, size_t length, int writable) {
    uintptr_t start = (uintptr_t)buffer;
    if (!length)
        return 0;
    if (start < ADDRESS_SPACE_USER_START || start >= ADDRESS_SPACE_USER_END ||
        length > ADDRESS_SPACE_USER_END - start)
        return -1;

    uint32_t flags = disableInterrupts();
    uint32_t end = start + length;
    uint32_t reservedEnd = ANON_BASE + as->anonymousPages * PAGE_SIZE;
    if (start < ANON_END && end > ANON_BASE && (start < ANON_BASE || end > reservedEnd)) {
        restoreInterrupts(flags);
        return -1;
    }

    for (uint32_t page = start & ~(PAGE_SIZE - 1); page < end; page += PAGE_SIZE) {
        if (page >= ANON_BASE && page < reservedEnd &&
            ensureAnonymousPage(as, page, ANON_SYSCALL_BUFFER) != 0) {
            restoreInterrupts(flags);
            return -1;
        }
        if (!addressSpaceUserPage(as, page, writable)) {
            restoreInterrupts(flags);
            return -1;
        }
    }
    restoreInterrupts(flags);
    return 0;
}

int userPrepareString(struct AddressSpace *as, const char *text) {
    while (userPrepareRange(as, text, 1, 0) == 0) {
        uintptr_t nextPage = ((uintptr_t)text & ~(PAGE_SIZE - 1)) + PAGE_SIZE;
        while ((uintptr_t)text < nextPage) {
            if (*text++ == '\0')
                return 0;
        }
    }
    return -1;
}
