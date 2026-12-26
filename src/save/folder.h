// The save's folder on the SD card: the files of the Wii's, by the same names and with the same contents.
#pragma once
#include <stdio.h>

int folder_open(const char *path);  // Makes it if need be, and finishes what a power cut left half done. 0 if there is none to write to.
int folder_ready(void);
int save_open(void);  // The same for the player's folder, if it was not done yet (nand.c).
FILE *folder_file(const char *wii_path, const char *mode);  // Of /tmp/<name> and of <home>/<name>. 0 for any other, or if it fails.
int folder_valid(const char *wii_path);
int folder_delete(const char *wii_path);
// The game wipes a save it finds damaged. A copy stays beside it, as <name>.bad, .bad2 and so on; without one, nothing is replaced.
int folder_replace(const char *name);  // tmp/<name> takes the place of <name>. At any moment one of the two is there and whole.
int folder_keep(const char *name);  // That copy, of a file found damaged.
int folder_has_room(unsigned long bytes);

#define FOLDER_HOME "/title/00010001/57463445/data"

extern int folder_full;  // For the tests: as if the card were full.
