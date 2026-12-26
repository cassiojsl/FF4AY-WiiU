#include "vertices.h"

#include "log.h"

enum { POSITION = 9, NORMAL = 10, COLOR = 11, TEXTURE = 13, FORMATS = 8, ATTRIBUTES = 26 };
enum { DIRECT = 1, SHORTS = 3, FLOATS = 4, RGBA8 = 5 };
enum { MOST_VERTICES = 65535, MOST_BYTES = MOST_VERTICES * 36 };  // GXBegin's count has 16 bits.

static uint32_t written[MOST_BYTES / 4 + 1];
static Vertex converted[MOST_VERTICES];
static uint8_t described[ATTRIBUTES];
static struct { uint8_t count, type, shift; } formats[FORMATS][ATTRIBUTES];
static uint32_t current, wanted;

uint32_t *volatile fifo_cursor = written, *volatile fifo_end = written + MOST_BYTES / 4;

void vertices_report(const char *function, uint32_t value) {
  static struct { const char *function; uint32_t value; } seen[64];
  static unsigned count;
  for (unsigned i = 0; i < count; i++) {
    if (seen[i].function == function && seen[i].value == value) return;
  }
  if (count == 64) return;
  seen[count].function = function, seen[count++].value = value;
  log_line("gx: %s %lx", function, (unsigned long)value);
}

void vertices_describe(uint32_t attribute, uint32_t type) {
  int known = attribute == POSITION || attribute == NORMAL || attribute == COLOR || attribute == TEXTURE;
  if (type > DIRECT || !known) {
    vertices_report("GXSetVtxDesc", attribute << 8 | type);
    return;
  }
  described[attribute] = type;
}

void vertices_clear_description(void) {
  for (int i = 0; i < ATTRIBUTES; i++) described[i] = 0;
}

void vertices_format(uint32_t format, uint32_t attribute, uint32_t count, uint32_t type, uint32_t shift) {
  int known = attribute == COLOR ? type == RGBA8 : type == FLOATS || (type == SHORTS && attribute != NORMAL);
  if (format >= FORMATS || attribute >= ATTRIBUTES || !known) {
    if (format < 4) vertices_report("GXSetVtxAttrFmt", attribute << 16 | count << 8 | type);  // main sets 4, and never draws with it.
    return;
  }
  formats[format][attribute].count = count, formats[format][attribute].type = type, formats[format][attribute].shift = shift;
}

void vertices_begin(uint32_t format, uint32_t count) {
  current = format % FORMATS, wanted = count > MOST_VERTICES ? MOST_VERTICES : count;
  fifo_cursor = written;
}

static const uint8_t *numbers(const uint8_t *from, uint32_t attribute, int count, float *out) {
  float scale = 1.0f / (1 << (formats[current][attribute].shift & 31));
  for (int i = 0; i < count; i++) {
    if (formats[current][attribute].type == FLOATS) {
      out[i] = *(const float *)from, from += 4;
    } else {
      out[i] = *(const int16_t *)from * scale, from += 2;
    }
  }
  return from;
}

static uint32_t bytes_of(uint32_t attribute, int count) {
  return described[attribute] ? count * (formats[current][attribute].type == FLOATS ? 4 : 2) : 0;
}

const Vertex *vertices_take(uint32_t *count) {
  int position = formats[current][POSITION].count ? 3 : 2, texture = formats[current][TEXTURE].count ? 2 : 1;
  uint32_t size = bytes_of(POSITION, position) + (described[NORMAL] ? 12 : 0) + (described[COLOR] ? 4 : 0) + bytes_of(TEXTURE, texture);
  uint32_t complete = size ? (uint32_t)((uint8_t *)fifo_cursor - (uint8_t *)written) / size : 0;
  if (complete > wanted) complete = wanted;
  const uint8_t *from = (const uint8_t *)written;
  for (uint32_t i = 0; i < complete; i++) {
    Vertex *v = &converted[i];
    float place[3] = {0}, st[2] = {0};
    if (described[POSITION]) from = numbers(from, POSITION, position, place);
    if (described[NORMAL]) from += 12;  // For the lights, which the game keeps off.
    uint32_t color = 0xFFFFFFFF;
    if (described[COLOR]) color = *(const uint32_t *)from, from += 4;
    if (described[TEXTURE]) from = numbers(from, TEXTURE, texture, st);
    v->x = place[0], v->y = place[1], v->z = place[2], v->s = st[0], v->t = st[1];
    *(uint32_t *)v->color = color;
  }
  fifo_cursor = written, wanted = 0;
  *count = complete;
  return converted;
}
