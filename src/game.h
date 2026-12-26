// Where our code meets the game's.
#pragma once
#include <stdint.h>

// Calls a function of the game with r2 and r13 as it wants them. Every call from a thread or callback of ours goes this way.
uint32_t game_enter(void *function, uint32_t first, uint32_t second);

// What the game reads at 0x80000000 on the Wii (config/patches.txt).
extern uint32_t g_low_memory[0x100 / 4];

extern uint32_t memory_ticks;  // What the game took to have its memory written out, since video.c last looked.
