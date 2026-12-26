// The Wii counts time at 60.75 MHz, the Wii U at 62.15625 MHz: exactly 216 to 221.
#pragma once
#include <stdint.h>

static inline uint64_t ticks_to_wii(uint64_t ticks) { return ticks / 221 * 216 + ticks % 221 * 216 / 221; }
static inline uint64_t ticks_from_wii(uint64_t ticks) { return ticks / 216 * 221 + ticks % 216 * 221 / 216; }
