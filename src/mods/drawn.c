// Two pictures have words: the hint of the button that shows the phase of the moon, and what a blow that fails says. The others are only numbers.
#include "mods/drawn.h"

#include <string.h>

#include "log.h"
#include "mods/language.h"

typedef struct { uint8_t *dots; const uint8_t *colors; uint32_t width, height, count; } Sheet;

static uint32_t big(const uint8_t *at, int bytes) {
  uint32_t value = 0;
  while (bytes--) value = value << 8 | *at++;
  return value;
}

// Of 8-bit dots, in blocks of 8 by 4, with a palette: as in pictures.c.
static int open_sheet(Sheet *s, uint8_t *tpl, uint32_t size) {
  if (size < 20) return 0;
  uint32_t image = big(tpl + 12, 4), palette = big(tpl + 16, 4);
  if (image > size - 12 || palette > size - 12) return 0;
  uint32_t at = big(tpl + image + 8, 4), from = big(tpl + palette + 8, 4);
  *s = (Sheet){tpl + at, tpl + from, big(tpl + image + 2, 2), big(tpl + image, 2), big(tpl + palette, 2)};
  uint32_t bytes = (s->width + 7) / 8 * ((s->height + 3) / 4) * 32;
  return big(tpl + image + 4, 4) == 9 && s->count && s->count <= 256 && at < size && bytes <= size - at && from < size && 2 * s->count <= size - from;
}
static uint8_t *dot(const Sheet *s, uint32_t x, uint32_t y) { return s->dots + (y / 4 * ((s->width + 7) / 8) + x / 8) * 32 + y % 4 * 8 + x % 8; }

// The color nearest to a gray, from 0 to 31, or one that is not seen, for less.
static uint8_t color(const Sheet *s, int gray) {
  int best = 0, least = 1 << 20;
  for (uint32_t i = 0; i < s->count; i++) {
    uint32_t c = big(s->colors + 2 * i, 2);
    int away = 1 << 19;
    if (gray < 0) away = c & 0x8000 ? away : (int)(c >> 12);
    else if (c & 0x8000) away = 0, away += ((int)(c >> 10 & 31) - gray) * ((int)(c >> 10 & 31) - gray), away += ((int)(c >> 5 & 31) - gray) * ((int)(c >> 5 & 31) - gray), away += ((int)(c & 31) - gray) * ((int)(c & 31) - gray);
    if (away < least) least = away, best = (int)i;
  }
  return (uint8_t)best;
}

// From '0', black, to '9', white. A space is not seen.
static void put(const Sheet *s, uint32_t x, uint32_t y, const char *const *rows, int count) {
  for (int r = 0; r < count; r++) for (int i = 0; rows[r][i]; i++) *dot(s, x + i, y + r) = color(s, rows[r][i] == ' ' ? -1 : (rows[r][i] - '0') * 31 / 9);
}

static int is_there(const Sheet *s, uint32_t x, uint32_t y, const char *const *rows, int count) {
  for (int r = 0; r < count; r++) for (int i = 0; rows[r][i]; i++) if (*dot(s, x + i, y + r) != color(s, rows[r][i] == ' ' ? -1 : (rows[r][i] - '0') * 31 / 9)) return 0;
  return 1;
}

// "Phase" is "Fase" in both languages: an F, and the end of the word moved next to it.
static void phase(const Sheet *s) {
  enum { TOP = 87, HIGH = 16, H = 12, H_WIDE = 10, WIDE = 52, ROWS = 14 };
  static const uint32_t starts[] = {18, 91};
  static const char *const f[ROWS] = {"0000000000  ", "004777777300", "005999999700", "005998666400", "005994000000", "005994000   ", "005998777300", "005999999500",
                                      "005998555200", "005994000000", "005994000   ", "00599400    ", "00599400    ", "00122100    "};
  if (s->width != 143 || s->height != 127 || is_there(s, starts[0], TOP + 1, f, ROWS)) return;  // The game may hand over the same twice.
  uint8_t none = color(s, -1);
  for (unsigned i = 0; i < 2; i++) {
    uint32_t x = starts[i];
    for (uint32_t y = TOP; y < TOP + HIGH; y++) {
      for (uint32_t c = H; c < WIDE && x + c < s->width; c++) *dot(s, x + c, y) = c + H_WIDE < WIDE && x + c + H_WIDE < s->width ? *dot(s, x + c + H_WIDE, y) : none;
    }
    put(s, x, TOP + 1, f, ROWS);
  }
}

static void miss(const Sheet *s, int language) {
  enum { LEFT = 19, TOP = 65, HIGH = 10 };
  static const char *const failed[2][HIGH] = {
    {"               111  ", "              1191  ", "1111111111111 1911  ", "1999111119191111111 ", "1911199919191999111 ", "1991919919191919111 ", "1911919919191919111 ", "1911199919191999111 ", "1111111111111111111 ", "                    "},
    {"                    ", "                    ", "11111               ", "199911111111111111  ", "191199199199919191  ", "199191191191919191  ", "191191191191919191  ", "199991191199919991  ", "111111111111111111  ", "                    "}};
  if (s->width == 80 && s->height == 75) put(s, LEFT, TOP, failed[language == LANGUAGE_PORTUGUESE], HIGH);
}

int drawn_words_in(const char *name) {
  return language_started() >= LANGUAGE_SPANISH && (!strcmp(name, "moonkey.gif") || strstr(name, "btl_system"));
}

void drawn_words(const char *name, uint8_t *tpl, uint32_t size) {
  Sheet sheet;
  if (!drawn_words_in(name)) return;
  if (!open_sheet(&sheet, tpl, size)) { log_line("language: %s is not as expected", name); return; }
  if (*name == 'm') phase(&sheet);
  else miss(&sheet, language_started());
}
