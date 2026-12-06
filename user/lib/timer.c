#include "timer.h"
#include "syscallNum.h"

uint64_t timerTicks(uint32_t *frequency) {
    uint32_t low, high, rate;
    __asm__ volatile ("int $0x80" : "=a"(low), "=d"(high), "=c"(rate)
                      : "a"(SYS_TIMER_TICKS) : "memory");
    if (frequency)
        *frequency = rate;
    
    return ((uint64_t)high << 32) | low;
}

uint64_t timerElapsed(uint64_t start) {
    return timerTicks(0) - start;
}
