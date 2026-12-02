#include "core/trace.h"
#include "hardware/io.h"
#include "task/lock.h"
#include "task/process.h"

#define QEMU_DEBUG_PORT 0xE9

static uint32_t sequence;

static void writeText(const char *text) {
    while (*text)
        outB(QEMU_DEBUG_PORT, (uint8_t)*text++);
}

static void writeNumber(uint32_t value) {
    char digits[10];
    unsigned count = 0;
    do {
        digits[count++] = '0' + value % 10;
        value /= 10;
    } while (value);

    while (count)
        outB(QEMU_DEBUG_PORT, (uint8_t)digits[--count]);
}

static void writeField(const char *name, uint32_t value) {
    writeText(" ");
    writeText(name);
    writeText("=");
    writeNumber(value);
}

void labTrace(const char *event, const char *firstName, uint32_t firstValue, const char *secondName, uint32_t secondValue) {
    uint32_t flags = disableInterrupts();
    struct Process *process = currentProcess();

    writeNumber(++sequence);
    writeText(" ");
    writeText(event);
    writeField("pid", process ? process->pid : 0);
    writeField(firstName, firstValue);
    writeField(secondName, secondValue);
    writeText("\n");

    restoreInterrupts(flags);
}
