// A Challenge Dungeon for The Crystals, Part 3, which has none.
#pragma once
#include <stdint.h>

uint32_t dungeon_map_bytes(uint32_t map, uint32_t bytes);  // The size of a map of it once made again, or 0 if it is another.
int dungeon_map_write(uint32_t to, uint32_t map, uint32_t bytes);
// A file of the game with what the dungeon adds, in new memory, or 0 to leave it. Size: before and after.
uint8_t *dungeon_file(const char *name, const uint8_t *from, uint32_t *size);
