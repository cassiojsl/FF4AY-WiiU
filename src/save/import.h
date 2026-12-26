// The save a Wii copied to its SD card, from the Wii's own settings, taken as the port's.
#pragma once
#include <stdint.h>

void import_drop(void);   // The player starts without it: one that was cut short is not to be done again over what is saved from now on.
int import_wanted(void);  // Whether there is nothing of the player's in the port's folder yet. The folder is open.
// All of it or nothing: 0 if it can't be, and then `why` says what is wrong. The file itself is only read. IMPORT_HALF: the card failed while
// the files were being put in place. The next time it is done again, and until then the game is not to be played.
enum { IMPORT_HALF = -1 };
int import_wii_save(const char *path, const uint8_t sd_key[16], const char **why);
