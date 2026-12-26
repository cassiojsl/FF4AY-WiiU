// For the tests: keeps what is played in memory, then writes ff4tay-sound.wav on the SD card.
#pragma once
#include <stdint.h>

void record_start(uint32_t seconds);
void record_block(const int16_t *block, uint32_t samples);  // By the sound thread. Left and right in turn.
void record_tick(void);                                     // By another, which writes the file when it is full.
