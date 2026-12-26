#include <string.h>
#include <whb/proc.h>

#include "gx/vertices.h"
#include "log.h"

static int failed;
#define CHECK(condition) do { if (!(condition)) { log_line("line %d: %s", __LINE__, #condition); failed = 1; } } while (0)

void put_float(float value);
void put_word(uint32_t value);
void put_half(int value);
uint32_t fifo_registers(void);

int main(void) {
  WHBProcInit();
  log_open();
  uint32_t count;
  const Vertex *v;

  // Flat, with only a color: fn_800131A8.
  vertices_clear_description();
  vertices_describe(9, 1), vertices_describe(11, 1);
  vertices_format(0, 9, 0, 4, 0), vertices_format(0, 11, 1, 5, 0);
  vertices_begin(0, 4);
  for (int i = 0; i < 4; i++) put_float(i + 0.5f), put_float(-i), put_word(0x11223344 + i);
  v = vertices_take(&count);
  CHECK(count == 4);
  CHECK(v[3].x == 3.5f && v[3].y == -3 && v[3].z == 0 && v[3].color[0] == 0x11 && v[3].color[3] == 0x47 && v[3].s == 0);
  vertices_take(&count);
  CHECK(count == 0);  // Only once.

  // All of it: fn_80019CA4.
  vertices_describe(10, 1), vertices_describe(13, 1);
  vertices_format(0, 9, 1, 4, 0), vertices_format(0, 13, 1, 3, 0);
  vertices_begin(0, 4);
  for (int i = 0; i < 4; i++) {
    put_float(i), put_float(2), put_float(3), put_float(9), put_float(9), put_float(9), put_word(0xFF000080), put_half(-7), put_half(300 + i);
  }
  v = vertices_take(&count);
  CHECK(count == 4 && v[2].x == 2 && v[2].y == 2 && v[2].z == 3 && v[2].color[0] == 0xFF && v[2].color[3] == 0x80 && v[2].s == -7 && v[2].t == 302);

  // Whole numbers: fn_8001AADC. No color here: white.
  vertices_clear_description();
  vertices_describe(9, 1), vertices_describe(13, 1);
  vertices_format(0, 9, 0, 3, 0);
  vertices_begin(0, 4);
  for (int i = 0; i < 4; i++) put_half(-100), put_half(i), put_half(5), put_half(6);
  put_half(1);  // Part of a fifth, which wasn't asked for.
  v = vertices_take(&count);
  CHECK(count == 4 && v[1].x == -100 && v[1].y == 1 && v[1].s == 5 && v[1].t == 6 && v[1].color[0] == 255 && v[1].color[3] == 255);

  vertices_begin(0, 4);
  put_half(1), put_half(2), put_half(3), put_half(4), put_half(5);  // One and a bit of the four.
  vertices_take(&count);
  CHECK(count == 1);

  vertices_begin(0, 8);
  CHECK(fifo_registers() == 0);

  // Past the end: dropped, and what follows stays.
  vertices_begin(0, 65535);
  static const uint32_t guard = 0x5AFE5AFE;
  *fifo_end = guard;
  for (int i = 0; i < 700000; i++) put_word(i);
  CHECK(fifo_cursor == fifo_end && *fifo_end == guard);
  vertices_take(&count);
  CHECK(count == 65535);

  vertices_report("GXBegin", 0x200), vertices_report("GXBegin", 0x200);
  log_line("vertices: %s", failed ? "failed" : "ok");
  while (WHBProcIsRunning()) {}
  WHBProcShutdown();
  return 0;
}
