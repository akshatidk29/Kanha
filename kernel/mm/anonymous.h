#ifndef KANHA_ANONYMOUS_H
#define KANHA_ANONYMOUS_H

#include <stddef.h>
#include <stdint.h>

struct AddressSpace;

// The stack already has a page table in this 4 MiB range.
#define ANON_BASE 0x00900000u
#define ANON_MAX_PAGES 64u

uint32_t anonymousReserve(struct AddressSpace *as, uint32_t pages);
uint32_t anonymousResident(struct AddressSpace *as);
void anonymousRelease(struct AddressSpace *as);
int anonymousClone(struct AddressSpace *child, struct AddressSpace *parent);
int anonymousHandleFault(struct AddressSpace *as, uint32_t address, uint32_t error);
int userPrepareRange(struct AddressSpace *as, const void *buffer, size_t length, int writable);
int userPrepareString(struct AddressSpace *as, const char *text);

#endif
