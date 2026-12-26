// A WAD, the file a WiiWare title is kept in, read in place: nothing of it is written anywhere.
#pragma once
#include <stdint.h>

typedef struct Wad Wad;

// 0 if it is not a whole WAD; then `why` says what is wrong, and `title` is still its title, or 0 if that can't be told.
Wad *wad_open(const char *path, uint64_t *title, const char **why);
void wad_close(Wad *wad);
uint64_t wad_title(const Wad *wad);
int wad_unlock(Wad *wad, const uint8_t common_key[16]);
int32_t wad_size(const Wad *wad, uint32_t index);                                         // Of a content, or -1 if there is none of this number.
int wad_read(Wad *wad, uint32_t index, uint32_t offset, void *out, uint32_t bytes);       // The bytes there were, or -1. Any thread may.
int wad_check(Wad *wad, uint32_t index);                                                  // Whether the content is what its maker put there.
uint32_t wad_count(const Wad *wad);
uint32_t wad_index(const Wad *wad, uint32_t place);  // Of the contents in their order, the number of each.
