// The words drawn over a picture made up: gray, from black to white, on colors that are not seen.
#include <stdlib.h>
#include <string.h>
#include <whb/proc.h>

#include "log.h"
#include "mods/drawn.h"
#include "mods/language.h"

enum { COLORS = 0x20, IMAGE = 0x220, DOTS = 0x240, CLEAR = 40, OLD = 50 };
static uint8_t tpl[0x8000];
static void word_at(int at, uint32_t v) { tpl[at] = v >> 24, tpl[at + 1] = v >> 16, tpl[at + 2] = v >> 8, tpl[at + 3] = v; }
static int dot(int wide, int x, int y) { return DOTS + (y / 4 * ((wide + 7) / 8) + x / 8) * 32 + y % 4 * 8 + x % 8; }

static void show(const char *name, int language, int wide, int high, int from, int to, int top, int bottom) {
  memset(tpl, 0, sizeof tpl), memset(tpl + DOTS, OLD, sizeof tpl - DOTS);
  word_at(12, IMAGE), word_at(16, 0x14), word_at(0x14, 0x01000000), word_at(0x18, 2), word_at(0x1c, COLORS);
  word_at(IMAGE, (uint32_t)high << 16 | (uint32_t)wide), word_at(IMAGE + 4, 9), word_at(IMAGE + 8, DOTS);
  for (int i = 0; i < 256; i++) {
    int c = i < 32 ? 0x8000 | i << 10 | i << 5 | i : i == CLEAR ? 0 : 0xfc00;
    tpl[COLORS + 2 * i] = c >> 8, tpl[COLORS + 2 * i + 1] = c;
  }
  for (int x = 0; x < wide; x++) for (int y = 0; y < high; y++) if (x % 7 == 3) tpl[dot(wide, x, y)] = 20;  // So that what is moved is seen.
  language_begin(language);
  drawn_words(name, tpl, sizeof tpl);
  uint8_t *once = malloc(sizeof tpl);
  memcpy(once, tpl, sizeof tpl);
  drawn_words(name, tpl, sizeof tpl);  // The game may hand over the same twice.
  if (memcmp(once, tpl, sizeof tpl)) log_line("not the same again");
  free(once);
  int changed = 0;
  for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++) changed += tpl[dot(wide, x, y)] != (x % 7 == 3 ? 20 : OLD);
  log_line("%s %d: %d changed", name, language, changed);
  for (int y = top; y < bottom; y++) {
    char row[160];
    for (int x = from; x < to; x++) { int c = tpl[dot(wide, x, y)]; row[x - from] = c == OLD ? '.' : c == CLEAR ? ' ' : '0' + c * 9 / 31; }
    row[to - from] = 0;
    log_line("|%s|", row);
  }
}

int main(void) {
  WHBProcInit();
  log_open();
  show("btl/btl_system.gif", LANGUAGE_ENGLISH, 80, 75, 0, 1, 0, 1);
  show("btl/btl_system.gif", LANGUAGE_FRENCH, 80, 75, 0, 1, 0, 1);
  show("btl/btl_system.gif", LANGUAGE_SPANISH, 80, 75, 18, 41, 64, 75);
  show("btl/btl_system.gif", LANGUAGE_PORTUGUESE, 80, 75, 18, 41, 64, 75);
  show("moonkey.gif", LANGUAGE_PORTUGUESE, 143, 127, 17, 72, 86, 104);
  show("camp.gif", LANGUAGE_PORTUGUESE, 80, 75, 0, 1, 0, 1);
  tpl[IMAGE + 8] = 0xff;
  drawn_words("moonkey.gif", tpl, sizeof tpl);
  drawn_words("moonkey.gif", tpl, 10);
  log_line("drawn: done");
  log_close();
  WHBProcShutdown();
  return 0;
}
