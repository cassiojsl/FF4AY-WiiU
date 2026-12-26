// A message in a window like those of the game, for when there is no game to draw one yet.
#pragma once
#include <stdint.h>

enum { WINDOW_TV = 1280 * 720, WINDOW_DRC = 896 * 480, WINDOW_LARGE = 1920 * 1080 };  // Dots of each side. The GamePad shows the first 854 of a row.

void window_draw(uint32_t *tv, uint32_t *drc, const char *text);
void window_enlarge(uint32_t *to, const uint32_t *tv);  // To WINDOW_LARGE, for a console set to 1080p.
