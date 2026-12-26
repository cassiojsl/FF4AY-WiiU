#include "load/window.h"

#include <stdlib.h>
#include <string.h>

#include "os/letters.h"
#include "os/settings.h"

// Sizes for 720 lines, as the game's windows have there. Its dots are three pixels.
enum { ACROSS = 1280, HIGH = 720, DRC_ACROSS = 854, DRC_PITCH = 896, DRC_HIGH = 480, DOT = 3, WIDTH = 960, MARGIN = 30, ABOVE = 18, LINE = 42, LINES = 14 };
enum { BLACK = 0x000000FF, THIN_BLACK = 0x0000009F, WHITE = 0xF8F8F8FF, GREY = 0xC8C8C8FF, DARK = 0x202020FF, NAVY = 0x252577FF };
enum { SMOOTH_ACROSS = 330, PIXEL_ACROSS = 272, CLASSIC_ACROSS = 265, UP = 384 };  // How large a dot of the letters is, in 256ths of a pixel.

typedef struct { const char *from; int count; } Line;
typedef struct { const uint8_t *data; uint32_t across, first, last, cell_width, cell_height, columns, pitch, widths, sheet; } Letters;

static uint32_t half(const uint8_t *at) { return at[0] << 8 | at[1]; }

static Letters read_letters(const uint8_t *d) {
  return (Letters){d, settings_classic() ? CLASSIC_ACROSS : settings_pixel() ? PIXEL_ACROSS : SMOOTH_ACROSS, half(d + 2), half(d + 4), half(d + 0x10), half(d + 0x12), half(d + 0x1a),
                   half(d + 0x1e), half(d + 0x22), half(d + 0x24) << 16 | half(d + 0x26)};
}

static int width_of(const Letters *l, unsigned char c) { return c < l->first || c > l->last ? 0 : l->data[l->widths + c - l->first] * l->across; }

static int split(const Letters *l, const char *text, Line *lines) {
  int count = 0, room = (WIDTH - 2 * MARGIN) * 256;
  while (*text && count < LINES) {
    int across = 0, at = 0, space = 0;
    for (; text[at] && text[at] != '\n'; at++) {
      across += width_of(l, text[at]);
      if (across > room) break;
      if (text[at] == ' ') space = at;
    }
    int cut = text[at] && text[at] != '\n';
    if (cut && space && text[at] != ' ') at = space;
    lines[count++] = (Line){text, at};
    text += at;
    if (*text == ' ' || *text == '\n') text++;
  }
  return count;
}

static void box(uint32_t *to, int left, int top, int right, int bottom, uint32_t color) {
  for (int y = top; y < bottom; y++) {
    for (int x = left; x < right; x++) to[y * ACROSS + x] = color;
  }
}

static void frame(uint32_t *to, int left, int top, int right, int bottom) {
  static const uint32_t before[] = {WHITE, GREY, DARK, NAVY}, after[] = {DARK, GREY, WHITE, NAVY};  // From the outside in.
  for (int i = 0; i < 4; i++) {
    int in = i * DOT, round = i < 2 ? (2 - i) * DOT : 0;
    int l = left + in, t = top + in, r = right - in, b = bottom - in;
    box(to, l + round, t, r - round, t + DOT, before[i]), box(to, l, t + round, l + DOT, b - round, before[i]);
    box(to, l + round, b - DOT, r - round, b, after[i]), box(to, r - DOT, t + round, r, b - round, after[i]);
    if (!i) {  // The step between the sides of the outer line, where the next one has its corner.
      box(to, l + DOT, t + DOT, l + 2 * DOT, t + 2 * DOT, WHITE), box(to, r - 2 * DOT, t + DOT, r - DOT, t + 2 * DOT, WHITE);
      box(to, l + DOT, b - 2 * DOT, l + 2 * DOT, b - DOT, WHITE), box(to, r - 2 * DOT, b - 2 * DOT, r - DOT, b - DOT, DARK);
    }
  }
  int inner = top + 4 * DOT, rows = bottom - 4 * DOT - inner;
  for (int y = 0; y < rows; y++) {
    int light = 0x3f - 0x22 * y / rows, blue = 0xd1 - 0x74 * y / rows;
    box(to, left + 4 * DOT, inner + y, right - 4 * DOT, inner + y + 1, (uint32_t)light << 24 | light << 16 | blue << 8 | 0xff);
  }
}

// 0 to 255: how much of the letter is at a dot of its cell. The sheet is in tiles of 8x8, two bits a dot.
static int ink(const Letters *l, int index, int x, int y) {
  if (x < 0 || y < 0 || x >= (int)l->cell_width || y >= (int)l->cell_height) return 0;
  x += index % l->columns * l->cell_width, y += index / l->columns * l->cell_height;
  const uint8_t *tile = l->data + l->sheet + (y / 8 * (l->pitch / 8) + x / 8) * 16;
  return l->data[0x2c + (half(tile + y % 8 * 2) >> (14 - 2 * (x % 8)) & 3)];
}

static uint32_t blend(uint32_t under, uint32_t over, int much) {
  uint32_t all = 0xff;
  for (int shift = 8; shift < 32; shift += 8) all |= ((under >> shift & 255) * (255 - much) + (over >> shift & 255) * much) / 255 << shift;
  return all;
}

static void letter(uint32_t *to, const Letters *l, unsigned char c, int left, int top, uint32_t color) {  // left in 256ths
  int index = c - l->first, start = left >> 8, end = ((left + (int)(l->cell_width * l->across)) >> 8) + 1;
  for (int y = 0; y < (int)l->cell_height * UP / 256; y++) {
    int v = (y * 256 + 128) * 256 / UP - 128, down = v & 255;
    for (int x = start; x <= end; x++) {
      int u = (x * 256 + 128 - left) * 256 / (int)l->across - 128, along = u & 255, i = u >> 8, j = v >> 8;
      int much = ((ink(l, index, i, j) * (256 - along) + ink(l, index, i + 1, j) * along) * (256 - down) +
                  (ink(l, index, i, j + 1) * (256 - along) + ink(l, index, i + 1, j + 1) * along) * down) >> 16;
      uint32_t *dot = to + (top + y) * ACROSS + x;
      if (much) *dot = blend(*dot, color, much * (int)(color & 255) / 255);
    }
  }
}

static void write(uint32_t *to, const Letters *l, Line line, int left, int top, uint32_t color) {
  left *= 256;
  for (int i = 0; i < line.count; i++) {
    unsigned char c = line.from[i];
    if (c > ' ' && width_of(l, c)) letter(to, l, c, left, top, color);
    left += width_of(l, c);
  }
}

// Two dots for every three: each is the mean of what it covers.
static void shrink(uint32_t *to, const uint32_t *from) {
  for (int y = 0; y < DRC_HIGH; y++) {
    int row = y / 2 * 3 + y % 2 * 2, second = y / 2 * 3 + 1;
    for (int x = 0; x < DRC_PITCH; x++) {
      if (x >= ACROSS * 2 / 3) {
        to[y * DRC_PITCH + x] = BLACK;
        continue;
      }
      int column = x / 2 * 3 + x % 2 * 2, middle = x / 2 * 3 + 1;
      uint32_t a = from[row * ACROSS + column], b = from[row * ACROSS + middle], c = from[second * ACROSS + column], d = from[second * ACROSS + middle], all = 0xff;
      for (int shift = 8; shift < 32; shift += 8) {
        all |= ((a >> shift & 255) * 4 + (b >> shift & 255) * 2 + (c >> shift & 255) * 2 + (d >> shift & 255)) / 9 << shift;
      }
      to[y * DRC_PITCH + x] = all;
    }
  }
}

void window_draw(uint32_t *tv, uint32_t *drc, const char *text) {
  Line lines[LINES];
  uint8_t *data = letters_unpack();
  box(tv, 0, 0, ACROSS, HIGH, BLACK);
  if (data) {
    Letters l = read_letters(data);
    int count = split(&l, text, lines), height = 2 * ABOVE + (count ? count : 1) * LINE, left = (ACROSS - WIDTH) / 2, top = (HIGH - height) / 2;
    frame(tv, left, top, left + WIDTH, top + height);
    for (int i = 0; i < count; i++) {
      int y = top + ABOVE + 3 + i * LINE;
      if (settings_pixel()) {  // The shadow they have in the game.
        write(tv, &l, lines[i], left + MARGIN - 1, y - 1, THIN_BLACK);
        for (int dot = 1; dot <= 2; dot++) write(tv, &l, lines[i], left + MARGIN + dot, y + dot, BLACK);
      }
      write(tv, &l, lines[i], left + MARGIN, y, 0xFFFFFFFF);
    }
    free(data);
  }
  shrink(drc, tv);
}

void window_enlarge(uint32_t *to, const uint32_t *tv) {
  for (int y = 0; y < HIGH * 3 / 2; y++) {
    int v = y * 4 > 1 ? y * 4 - 1 : 0, row = v / 6, down = v % 6, below = row < HIGH - 1 ? ACROSS : 0;  // In sixths of a dot.
    for (int x = 0; x < ACROSS * 3 / 2; x++) {
      int u = x * 4 > 1 ? x * 4 - 1 : 0, along = u % 6, beside = u / 6 < ACROSS - 1;
      const uint32_t *from = tv + row * ACROSS + u / 6;
      uint32_t all = 0xff;
      if (from[0] == from[beside] && from[0] == from[below] && from[0] == from[below + beside]) all = from[0];
      else for (int shift = 8; shift < 32; shift += 8) {
        all |= (((from[0] >> shift & 255) * (6 - along) + (from[beside] >> shift & 255) * along) * (6 - down) +
                ((from[below] >> shift & 255) * (6 - along) + (from[below + beside] >> shift & 255) * along) * down) / 36 << shift;
      }
      *to++ = all;
    }
  }
}
