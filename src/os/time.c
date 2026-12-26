#include <coreinit/time.h>

#include "game.h"
#include "ticks.h"

uint64_t g_OSGetTime(void) { return ticks_to_wii(OSGetTime()); }
uint32_t g_OSGetTick(void) { return (uint32_t)ticks_to_wii(OSGetTime()); }

// The calendar is the same on both, as is the year their clocks count from.
void g_OSTicksToCalendarTime(uint64_t ticks, OSCalendarTime *out) { OSTicksToCalendarTime(ticks_from_wii(ticks), out); }
