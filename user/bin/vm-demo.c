#include "stdio.h"
#include "string.h"
#include "ulib.h"

#define DEMO_PAGES 16u
#define PAGE_SIZE 4096u

static int compareFork(void) {
    volatile uint8_t *region = anonReserve(4);
    if (!region)
        return 1;
    region[0] = 11;
    region[2 * PAGE_SIZE] = 22;
    uint32_t before = anonResident();
    int child = fork();
    if (child < 0)
        return 1;
    if (child == 0) {
        uint32_t inherited = anonResident();
        if (inherited != before || region[0] != 11 || region[2 * PAGE_SIZE] != 22 ||
            region[PAGE_SIZE] != 0)
            return 1;
        region[0] = 99;
        printf("vm-demo: child resident %u -> %u, page 0 = %u\n",
               inherited, anonResident(), (unsigned)region[0]);
        return 0;
    }

    int status;
    if (waitpid(child, &status, 0) != child || status != 0 ||
        anonResident() != before || region[0] != 11)
        return 1;
    printf("vm-demo: parent resident %u, page 0 = %u\n", before, (unsigned)region[0]);
    anonRelease();
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        puts("Usage: vm-demo sparse|full|outside|inherit");
        return 1;
    }

    if (strcmp(argv[1], "inherit") == 0)
        return compareFork();

    int full = strcmp(argv[1], "full") == 0;
    int outside = strcmp(argv[1], "outside") == 0;
    if (!full && !outside && strcmp(argv[1], "sparse") != 0) {
        puts("Usage: vm-demo sparse|full|outside|inherit");
        return 1;
    }

    volatile uint8_t *region = anonReserve(outside ? 1 : DEMO_PAGES);
    if (!region) {
        puts("vm-demo: reservation failed");
        return 1;
    }
    if (outside) {
        puts("vm-demo: reading beyond the reserved page");
        return region[PAGE_SIZE];
    }
    printf("vm-demo: resident after reserve %u\n", anonResident());

    uint32_t touched = 0;
    for (uint32_t i = 0; i < DEMO_PAGES; i++) {
        if (!full && i != 0 && i != 7 && i != 15)
            continue;

        volatile uint8_t *page = region + i * PAGE_SIZE;
        uint8_t value = (uint8_t)(i + 1);
        // Page 7 is first touched by a store. Other pages are first read.
        if (i == 7)
            page[0] = value;
        if (page[PAGE_SIZE - 1] != 0 || (i != 7 && page[0] != 0)) {
            puts("vm-demo: page was not zero-filled");
            return 1;
        }
        page[0] = value;
        touched++;
    }

    for (uint32_t i = 0; i < DEMO_PAGES; i++) {
        if (full || i == 0 || i == 7 || i == 15) {
            if (region[i * PAGE_SIZE] != i + 1) {
                puts("vm-demo: readback failed");
                return 1;
            }
        }
    }
    printf("vm-demo: touched %u, resident after access %u\n", touched, anonResident());
    anonRelease();
    printf("vm-demo: resident after release %u\n", anonResident());
    return 0;
}
