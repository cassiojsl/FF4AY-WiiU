// From Part 2 of The Crystals to the world of Part 1, and back.
#pragma once
#include <stdint.h>

uint32_t planet_map_bytes(uint32_t map, uint32_t bytes, uint32_t print);  // The size of a map once made again, or 0 to leave it.
int planet_map_write(uint32_t to, uint32_t map, uint32_t bytes, uint32_t print);
uint8_t *planet_file(const char *name, const uint8_t *from, uint32_t *size);  // As dungeon_file.
extern uint32_t planet_test;
