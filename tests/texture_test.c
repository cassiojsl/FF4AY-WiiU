#include <string.h>
#include <whb/proc.h>

#include "gx/texture_decode.h"
#include "log.h"

static int failed;
static uint32_t out[24 * 24];
#define CHECK(condition) do { if (!(condition)) { log_line("line %d: %s", __LINE__, #condition); failed = 1; } } while (0)
#define PIXEL(x, y) out[(y) * 16 + (x)]
#define IS(x, y, rgba) do { if (PIXEL(x, y) != (rgba)) { log_line("line %d: %08lx, not %08lx", __LINE__, (unsigned long)PIXEL(x, y), (unsigned long)(rgba)); failed = 1; } } while (0)

static int decode(int format, const void *image, int width, int height, const uint16_t *palette, int palette_format) {
  memset(out, 0xEE, sizeof out);
  return texture_decode(format, image, width, height, palette, palette_format, (uint8_t *)out, 16);
}

int main(void) {
  WHBProcInit();
  log_open();
  static uint8_t b[256];
  static uint16_t h[64];

  memset(b, 0, sizeof b);
  b[0] = 0x0F, b[4] = 0x80, b[32] = 0x70;  // I4: tiles of 8 x 8, 4 bytes a row.
  CHECK(decode(0, b, 16, 8, 0, 0));
  IS(0, 0, 0); IS(1, 0, 0xFFFFFFFF); IS(0, 1, 0x88888888); IS(8, 0, 0x77777777);
  b[0] = 0x12, b[8] = 0x34, b[32] = 0x56;  // I8: 8 x 4.
  CHECK(decode(1, b, 16, 8, 0, 0));
  IS(0, 0, 0x12121212); IS(0, 1, 0x34343434); IS(8, 0, 0x56565656);
  memset(b, 0, sizeof b);
  b[1] = 0xF3, b[32] = 0x0A;  // IA4: 8 x 4, alpha first.
  CHECK(decode(2, b, 16, 4, 0, 0));
  IS(1, 0, 0x333333FF); IS(8, 0, 0xAAAAAA00);
  h[0] = 0x40C0, h[5] = 0xFF10, h[16] = 0x0102;  // IA8: 4 x 4.
  CHECK(decode(3, h, 8, 4, 0, 0));
  IS(0, 0, 0xC0C0C040); IS(1, 1, 0x101010FF); IS(4, 0, 0x02020201);
  h[0] = 0xF800, h[1] = 0x07E0, h[2] = 0x001F, h[3] = 0x8410;  // RGB565
  CHECK(decode(4, h, 4, 4, 0, 0));
  IS(0, 0, 0xFF0000FF); IS(1, 0, 0x00FF00FF); IS(2, 0, 0x0000FFFF); IS(3, 0, 0x848284FF);
  h[0] = 0x8000 | 31 << 10, h[1] = 0x7F00, h[2] = 0x0F00, h[3] = 0x3123;  // RGB5A3
  CHECK(decode(5, h, 4, 4, 0, 0));
  IS(0, 0, 0xFF0000FF); IS(1, 0, 0xFF0000FF); IS(2, 0, 0xFF000000); IS(3, 0, 0x1122336D);
  memset(b, 0, sizeof b);
  b[0] = 0x11, b[1] = 0x22, b[32] = 0x33, b[33] = 0x44, b[2 * 5] = 0x55, b[64 + 1] = 0x99;  // RGBA8: 4 x 4, alpha and red, then green and blue.
  CHECK(decode(6, b, 8, 4, 0, 0));
  IS(0, 0, 0x22334411); IS(1, 1, 0x00000055); IS(4, 0, 0x99000000);

  static uint16_t palette[256];
  palette[0] = 0x40C0, palette[3] = 0xF800, palette[15] = 0x7F00, palette[200] = 0x801F;
  memset(b, 0, sizeof b);
  b[0] = 0x3F;  // CI4: 8 x 8.
  CHECK(decode(8, b, 8, 8, palette, 1));
  IS(0, 0, 0xFF0000FF);
  CHECK(decode(8, b, 8, 8, palette, 0));
  IS(2, 0, 0xC0C0C040);
  CHECK(decode(8, b, 8, 8, palette, 2));
  IS(1, 0, 0xFF0000FF);
  b[0] = 200, b[8] = 3;  // CI8: 8 x 4.
  CHECK(decode(9, b, 8, 4, palette, 2));
  IS(0, 0, 0x0000FFFF);
  h[0] = 0xC000 | 200, h[4] = 3;  // CI14X2: 4 x 4, the two high bits unused.
  CHECK(decode(10, h, 4, 4, palette, 1));
  IS(0, 1, 0xFF0000FF);

  // CMPR: tiles of 8 x 8 made of four of 4 x 4. Four colors if the first is greater, else three and nothing.
  memset(b, 0, sizeof b);
  const uint8_t four[8] = {0xF8, 0x00, 0x00, 0x1F, 0x1B, 0, 0, 0}, three[8] = {0x00, 0x1F, 0xF8, 0x00, 0x1B, 0, 0, 0};
  memcpy(b, four, 8), memcpy(b + 8, three, 8), memcpy(b + 16, three, 8);
  CHECK(decode(14, b, 8, 8, 0, 0));
  IS(0, 0, 0xFF0000FF); IS(1, 0, 0x0000FFFF);
  CHECK((PIXEL(2, 0) >> 24) >= 0x9E && (PIXEL(2, 0) >> 24) <= 0xAA && (PIXEL(3, 0) >> 24) >= 0x54 && (PIXEL(3, 0) >> 24) <= 0x61);
  IS(4, 0, 0x0000FFFF); IS(5, 0, 0xFF0000FF); IS(0, 4, 0x0000FFFF);
  CHECK((PIXEL(6, 0) >> 24) >= 0x7E && (PIXEL(6, 0) >> 24) <= 0x81 && (PIXEL(7, 0) & 0xFF) == 0);

  // Not a whole number of tiles: nothing else is written.
  for (int format = 0; format < 15; format++) {
    if (!texture_bytes(format, 5, 3)) continue;
    CHECK(decode(format, b, 5, 3, palette, 1));
    CHECK(PIXEL(4, 2) != 0xEEEEEEEE && PIXEL(5, 0) == 0xEEEEEEEE && PIXEL(0, 3) == 0xEEEEEEEE && PIXEL(5, 2) == 0xEEEEEEEE);
  }
  CHECK(!decode(7, b, 4, 4, 0, 0) && !decode(8, b, 8, 8, 0, 0) && !texture_bytes(7, 8, 8));
  CHECK(texture_bytes(0, 9, 8) == 64 && texture_bytes(6, 4, 4) == 64 && texture_bytes(14, 8, 8) == 32 && texture_bytes(5, 640, 456) == 640 * 456 * 2);
  log_line("texture: %s", failed ? "failed" : "ok");
  while (WHBProcIsRunning()) {}
  WHBProcShutdown();
  return 0;
}
