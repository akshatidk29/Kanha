#include "hardware/io.h"
#include "hardware/pic.h"
#include "hardware/timer.h"
#include "task/lock.h"
#include "task/scheduler.h"

volatile uint32_t ticks;
static volatile uint32_t tickHigh;
static uint32_t tickFrequency;

void pitInitialize(uint32_t freq){
    uint32_t divisor = PIT_FREQ / freq;
    ticks = 0;
    tickHigh = 0;
    tickFrequency = freq;

    outB(PIT_COMMAND,  PIT_MODE_SQWAVE);
    outB(PIT_CHANNEL0, divisor & 0xFF);
    outB(PIT_CHANNEL0, (divisor >> 8) & 0xFF);
}

uint64_t pitTicks(void) {
    uint32_t flags = disableInterrupts();
    uint64_t value = ((uint64_t)tickHigh << 32) | ticks;
    restoreInterrupts(flags);
    return value;
}

uint32_t pitTickFrequency(void) {
    return tickFrequency;
}

void irqHandlerTimer(void){
    if (++ticks == 0)
        tickHigh++;
    picSendEOI(0);
    schedulerTimer();
}
