#pragma once
#include <stdint.h>

// Nintendo's LZ77, type 0x11. 0 if it is damaged; otherwise to be freed.
uint8_t *lz_decompress(const uint8_t *data, uint32_t size, uint32_t *out_size);
