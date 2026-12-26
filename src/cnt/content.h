// What the Wii calls contents: the files of a title, by number. They are read from the player's WADs.
#pragma once
#include <stdint.h>

#include "load/wad.h"

#define TITLE_GAME 0x0001000157463445ull
#define TITLE_DLC 0x0001000577463445ull

enum { CONTENT_MISSING = -106, CONTENT_INVALID = -1017 };  // As the Wii's storage and its ES service number them.

int content_use(uint64_t title, Wad *wad);  // From here on this is the title. 0 if it is not one of the two, or is there already.
Wad *content_wad(uint64_t title);           // Or 0.
int content_title_exists(uint64_t title);
int content_open(uint64_t title, uint32_t index);        // A number from 0, or CONTENT_MISSING.
int content_read(int file, void *out, uint32_t length);  // The bytes there were, fewer at the end of the file.
int content_seek(int file, int32_t offset, int from);    // from: 0 start, 1 here, 2 end. The new place.
int content_close(int file);
