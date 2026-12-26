// The game is not in this program, only the room for it. This puts it there, from main.dol of the player's own copy.
#pragma once
#include <stdint.h>

// Returns 0, or why it could not. Nothing of the game may have run or been read before.
extern const char fill_other[];  // This one, for a program that is not the one the recipe is for.
const char *fill(const uint8_t *dol, uint32_t size);
