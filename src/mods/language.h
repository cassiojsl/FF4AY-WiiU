// The game in Spanish or Portuguese. Adapted from ff4tay-recomp's spanish.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
#pragma once
#include <stdint.h>

#include "mods/choices.h"  // LANGUAGE_ENGLISH and the others.

void language_open(const char *folder);  // Where the folder translations is, in the program itself. The one chosen is the one from then on,
void language_again(void);               // and here again.
int language_started(void);              // Which that is.
int language_has(int language);          // Whether all its files are there.

// A file of the game just read, by its name there. How long it is once translated, at *made, which is to be freed; or 0 to leave it.
uint32_t language_file(const char *name, const uint8_t *from, uint32_t size, uint8_t **made);
void language_begin(int language);  // Only for the tests, as is:
void language_texts(int file, char *text, uint32_t size);  // The texts of a file, copied.
