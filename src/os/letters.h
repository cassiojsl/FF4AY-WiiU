// The letters packed as the Wii kept its own. The game unpacks them by itself; the port's messages come before there is a game.
#pragma once
#include <stdint.h>

const uint8_t *letters(uint32_t *bytes);  // Those chosen: smooth, or pixel ones.
uint8_t *letters_unpack(void);            // The same, unpacked, to be freed. 0 without memory.
uint8_t *letters_unpack_large(void);  // The smooth ones twice as large: LARGE by LARGE, four bits a dot, line after line. To be freed.
enum { LARGE = 1024 };
