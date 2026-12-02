#ifndef KANHA_TRACE_H
#define KANHA_TRACE_H

#include <stdint.h>

#ifdef KANHA_TEACHING
void labTrace(const char *event, const char *firstName, uint32_t firstValue, const char *secondName, uint32_t secondValue);

#define LAB_TRACE(...) labTrace(__VA_ARGS__)
#else
#define LAB_TRACE(...) ((void)0)
#endif

#endif
