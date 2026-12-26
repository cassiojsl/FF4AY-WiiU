// The player's choices (src/mods/choices.h) as the rest of the port asks for them.
#pragma once
#include <stdint.h>

int settings_wide(void);  // 16:9, the default, or 4:3.
int settings_soft(void);  // All that is stretched blurred by the bilinear filter, as on the Wii. Off by default.
int settings_pixel(void);  // Pixel letters instead of smooth ones. Off by default.
int settings_classic(void);  // And of those, the second ones.
void font_again(void);  // font.c: unpacks the letters chosen now over the ones in use.
int font_has(uint32_t address);  // Whether an image, by its place in the Wii's memory, is of letters.
int font_has_smooth(uint32_t address);  // Of the smooth ones, and not the Japanese ones of the game.
