// Turns the game's voices into sound: blocks of 3 ms, at 32 kHz. Nothing here is of the Wii U, and the same voices always give the same sound.
#pragma once
#include "voice.h"

enum { MIXER_FRAME = 96 };

void mixer_open(void);
// Memory where samples may be. A voice that would read elsewhere is stopped.
void mixer_allow(const void *start, uint32_t size);
uint32_t mixer_astray(void);  // How many were.

void mixer_start(int32_t left[MIXER_FRAME], int32_t right[MIXER_FRAME]);
void mixer_voice(Voice *voice, int32_t left[MIXER_FRAME], int32_t right[MIXER_FRAME]);  // Adds one block and moves the voice on.
// The volume goes from one to the other along the block. 0x8000 is 1.
void mixer_finish(const int32_t left[MIXER_FRAME], const int32_t right[MIXER_FRAME], uint16_t from, uint16_t to, int16_t out[2 * MIXER_FRAME]);
