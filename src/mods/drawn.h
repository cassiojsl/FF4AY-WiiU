// The words that are part of a picture of the game's.
#pragma once
#include <stdint.h>

int drawn_words_in(const char *name);  // Whether it is one of those, and the language is not the game's.
void drawn_words(const char *name, uint8_t *tpl, uint32_t size);  // Puts ours in the place of the French ones.
