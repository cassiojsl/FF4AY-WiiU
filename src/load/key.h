// The Wii's two keys the port needs: the common key opens the WADs, the SD key a save that a Wii put on the card. None is in this program.
// Only the right key is ever taken: its SHA-1 is known. No key is logged or shown.
#pragma once
#include <stdint.h>

enum { KEY_COMMON, KEY_SD, KEYS };

int key_find(const char *folder, int which, uint8_t key[16]);   // In the folder, or in the console itself.
int key_parse(const char *text, uint32_t size, int which, uint8_t key[16]);  // Written as in C, among anything else.

// From the Dolphin project's page, into the folder as well. Takes up to 15 seconds, or until `stop`. 0 if it could not be had.
int key_fetch(const char *folder, int which, uint8_t key[16], const volatile int *stop);
