#include "stdio.h"
#include "ulib.h"

int main(int argc, char **argv) {
    if (argc != 2 || argv[1][0] == '\0') {
        printf(COLOR_CYAN "Usage: sleepdemo <milliseconds>" COLOR_RESET "\n");
        return 1;
    }

    uint32_t ms = 0;
    for (const char *arg = argv[1]; *arg; arg++) {
        if (*arg < '0' || *arg > '9') {
            printf("sleepdemo: expected milliseconds as an unsigned integer\n");
            return 1;
        }
        uint32_t digit = *arg - '0';
        if (ms > (UINT32_MAX - digit) / 10) {
            printf("sleepdemo: interval is too large\n");
            return 1;
        }
        ms = ms * 10 + digit;
    }

    sleep(ms);
    printf("sleepdemo: requested %u ms\n", ms);
    return 0;
}
