// The Wii's texture formats, turned into plain red, green, blue and alpha.
#pragma once
#include <stdint.h>

enum {
  TEXTURE_I4 = 0, TEXTURE_I8 = 1, TEXTURE_IA4 = 2, TEXTURE_IA8 = 3, TEXTURE_RGB565 = 4, TEXTURE_RGB5A3 = 5, TEXTURE_RGBA8 = 6,
  TEXTURE_CI4 = 8, TEXTURE_CI8 = 9, TEXTURE_CI14 = 10, TEXTURE_CMPR = 14,
};
enum { PALETTE_IA8, PALETTE_RGB565, PALETTE_RGB5A3 };

uint32_t texture_bytes(uint32_t format, uint32_t width, uint32_t height);  // 0 if there is no such format.

// `pitch` counts pixels. Returns 0 if there is no such format, or if it needs a palette and has none.
int texture_decode(uint32_t format, const void *image, uint32_t width, uint32_t height, const uint16_t *palette, uint32_t palette_format,
                   uint8_t *rgba, uint32_t pitch);
