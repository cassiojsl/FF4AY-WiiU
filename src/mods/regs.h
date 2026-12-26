// What a function called by config/hooks.txt gets: the registers of the game there, which it can change.
#pragma once
#include <stdint.h>

typedef struct { uint32_t r[32], cr, lr, ctr, xer; } Regs;  // As tools/hooks.py lays them out. r[1] can only be read.

static inline uint32_t word(uint32_t at) { return *(volatile uint32_t *)at; }
static inline uint32_t byte(uint32_t at) { return *(volatile uint8_t *)at; }
static inline void put_word(uint32_t at, uint32_t value) { *(volatile uint32_t *)at = value; }
static inline void put_byte(uint32_t at, uint32_t value) { *(volatile uint8_t *)at = (uint8_t)value; }
