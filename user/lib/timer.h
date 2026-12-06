#ifndef KANHA_USER_TIMER_H
#define KANHA_USER_TIMER_H

#include <stdint.h>

// Guest PIT ticks since boot.
uint64_t timerTicks(uint32_t *frequency);
uint64_t timerElapsed(uint64_t start);

#endif
