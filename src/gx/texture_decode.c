#include "texture_decode.h"

// Images are made of tiles of 32 bytes (64 for RGBA8), each with its rows one after another.
static int shape(uint32_t format, uint32_t *width, uint32_t *height, uint32_t *bytes) {
  *bytes = 32;
  switch (format) {
    case TEXTURE_I4: case TEXTURE_CI4: case TEXTURE_CMPR: *width = 8, *height = 8; return 1;
    case TEXTURE_I8: case TEXTURE_IA4: case TEXTURE_CI8: *width = 8, *height = 4; return 1;
    case TEXTURE_RGBA8: *width = 4, *height = 4, *bytes = 64; return 1;
    case TEXTURE_IA8: case TEXTURE_RGB565: case TEXTURE_RGB5A3: case TEXTURE_CI14: *width = 4, *height = 4; return 1;
    default: return 0;
  }
}

uint32_t texture_bytes(uint32_t format, uint32_t width, uint32_t height) {
  uint32_t w, h, bytes;
  if (!shape(format, &w, &h, &bytes)) return 0;
  return (width + w - 1) / w * ((height + h - 1) / h) * bytes;
}

static uint32_t rgba(uint32_t r, uint32_t g, uint32_t b, uint32_t a) { return r << 24 | g << 16 | b << 8 | a; }
static uint32_t grey(uint32_t i, uint32_t a) { return rgba(i, i, i, a); }
static uint32_t five(uint32_t v) { return (v & 31) << 3 | (v & 31) >> 2; }
static uint32_t six(uint32_t v) { return (v & 63) << 2 | (v & 63) >> 4; }
static uint32_t four(uint32_t v) { return (v & 15) * 17; }
static uint32_t three(uint32_t v) { return (v & 7) << 5 | (v & 7) << 2 | (v & 7) >> 1; }
static uint32_t rgb565(uint32_t v) { return rgba(five(v >> 11), six(v >> 5), five(v), 255); }
static uint32_t rgb5a3(uint32_t v) {
  return v & 0x8000 ? rgba(five(v >> 10), five(v >> 5), five(v), 255) : rgba(four(v >> 8), four(v >> 4), four(v), three(v >> 12));
}
static uint32_t sixteen(uint32_t palette_format, uint32_t v) {
  return palette_format == PALETTE_IA8 ? grey(v & 255, v >> 8) : palette_format == PALETTE_RGB565 ? rgb565(v) : rgb5a3(v);
}

// Between two colors, in eighths of the first, as the chip does it.
static uint32_t mix(uint32_t a, uint32_t b, uint32_t eighths) {
  uint32_t out = 0;
  for (int shift = 8; shift < 32; shift += 8) out |= ((a >> shift & 255) * eighths + (b >> shift & 255) * (8 - eighths)) >> 3 << shift;
  return out | 255;
}

static uint32_t cmpr(const uint8_t *tile, uint32_t x, uint32_t y) {
  const uint8_t *block = tile + (y / 4 * 2 + x / 4) * 8;
  uint32_t v0 = block[0] << 8 | block[1], v1 = block[2] << 8 | block[3], c0 = rgb565(v0), c1 = rgb565(v1);
  switch (block[4 + y % 4] >> (6 - x % 4 * 2) & 3) {
    case 0: return c0;
    case 1: return c1;
    case 2: return v0 > v1 ? mix(c0, c1, 5) : mix(c0, c1, 4);
    default: return v0 > v1 ? mix(c0, c1, 3) : mix(c0, c1, 4) & ~255u;
  }
}

int texture_decode(uint32_t format, const void *image, uint32_t width, uint32_t height, const uint16_t *palette, uint32_t palette_format,
                   uint8_t *out, uint32_t pitch) {
  uint32_t w, h, bytes, looked_up[256];
  if (!shape(format, &w, &h, &bytes)) return 0;
  if (format >= TEXTURE_CI4 && format <= TEXTURE_CI14 && !palette) return 0;
  if (format == TEXTURE_CI4 || format == TEXTURE_CI8) {
    for (int i = 0; i < (format == TEXTURE_CI4 ? 16 : 256); i++) looked_up[i] = sixteen(palette_format, palette[i]);
  }
  const uint8_t *tile = image;
  for (uint32_t top = 0; top < height; top += h) {
    for (uint32_t left = 0; left < width; left += w, tile += bytes) {
      uint32_t rows = height - top < h ? height - top : h, columns = width - left < w ? width - left : w;
      for (uint32_t y = 0; y < rows; y++) {
        uint32_t *to = (uint32_t *)out + (top + y) * pitch + left;
        for (uint32_t x = 0; x < columns; x++) {
          uint32_t i = y * w + x, nibble = tile[i / 2] >> (i & 1 ? 0 : 4) & 15, half = bytes == 64 || w == 8 ? 0 : tile[i * 2] << 8 | tile[i * 2 + 1];
          switch (format) {
            case TEXTURE_I4: to[x] = nibble * 0x11111111u; break;
            case TEXTURE_I8: to[x] = tile[i] * 0x01010101u; break;
            case TEXTURE_IA4: to[x] = grey(four(tile[i]), four(tile[i] >> 4)); break;
            case TEXTURE_IA8: to[x] = grey(half & 255, half >> 8); break;
            case TEXTURE_RGB565: to[x] = rgb565(half); break;
            case TEXTURE_RGB5A3: to[x] = rgb5a3(half); break;
            case TEXTURE_RGBA8: to[x] = rgba(tile[i * 2 + 1], tile[32 + i * 2], tile[33 + i * 2], tile[i * 2]); break;
            case TEXTURE_CI4: to[x] = looked_up[nibble]; break;
            case TEXTURE_CI8: to[x] = looked_up[tile[i]]; break;
            case TEXTURE_CI14: to[x] = sixteen(palette_format, palette[half & 0x3FFF]); break;
            case TEXTURE_CMPR: to[x] = cmpr(tile, x, y); break;
          }
        }
      }
    }
  }
  return 1;
}
