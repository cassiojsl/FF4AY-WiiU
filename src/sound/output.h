// Plays blocks of 3 ms on the TV and the GamePad, asking for each a little before its time.
#pragma once
#include <stdint.h>

enum { OUTPUT_BLOCK = 96 };  // Samples for each side, at 32 kHz.
// `next` runs in a thread of its own on core 1, above all the game's: left and right in turn. 0 if there is no sound to be had.
int output_open(void (*next)(int16_t out[2 * OUTPUT_BLOCK]), int silent);
void output_pause(int on);  // Stops where it is, and goes on from there.
int output_rests(void);  // It has faded out and stopped, some 6 ms after that, or was never open.
void output_close(void);
uint32_t output_late(void);  // Blocks that were not ready in time, and were silent.
