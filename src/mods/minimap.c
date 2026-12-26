// Adapted from ff4tay-recomp's minimap.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
//
// It shows the 17 x 17 tiles around the player, and only the ground that can be walked to from where the party has been, so the empty parts of
// a map, outside its walls, stay dark. What it reads of the map (the game + 0x6C994):
//   the layers of walls, a byte for each tile: 1, 7 and 0x20-0x3F block (a chest or a person stands there); 2 takes the one who steps there to
//   the second layer and 3 back to the first, if the map has two; 0x13 is a save point, 0x40-0x4F a way out, and the rest is free;
//   the events: +1 / +2 the tile, +3 / +4 the size, +5 the kind, +0x15 the layer a chest is on, +0x16 its flag, a bit of those at +0xA4;
//   the objects, 0x70 bytes each: +0 its kind (0x7D is the player), +8 its layer, +0xC / +0x10 the tile it is on.
#include "mods/minimap.h"

#include <gx2/enum.h>
#include <gx2/mem.h>
#include <gx2/surface.h>
#include <gx2/utils.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gx/gx.h"
#include "log.h"
#include "mods/regs.h"
#include "options.h"

enum { MOST_SIDE = 255, MOST_EVENTS = 255, OBJECTS_MOST = 16, SIDE = 17, HALF = SIDE / 2 };
enum { MODE = 0xa8, NEXT_MODE = 0xac, ON_MAP = 3, FIELD = 0x6c994 };
enum { STATE = 0x270, EVENT_RUNNING = 0x2c4, MENU_STATE = 0x3224, NO_EVENT = -1, MAP = 0x274, MAP_WIDTH = 0x28c, MAP_HEIGHT = 0x290, MAP_FLAGS = 0x2b0, SECOND_WALLS = 8, EVENT_COUNT = 0x368, EVENTS = 0x36c,
       WALLS = 0x378, FOLLOWED = 0x2d8, OBJECTS = 0x504, OBJECT_BYTES = 0x70, OBJECT_LAYER = 8, OBJECT_X = 0xc, OBJECT_Y = 0x10, PLAYER = 0x7d, CHESTS = 0xa4 };
enum { EVENT_X = 1, EVENT_Y = 2, EVENT_ACROSS = 3, EVENT_DOWN = 4, EVENT_KIND = 5, EVENT_LAYER = 0x15, EVENT_FLAG = 0x16, CHEST = 3, DOOR = 4 };
enum { FREE, BLOCKED, STAIRS, SAVE, EXIT };        // What a tile is, in the game's walls.
enum { VOID, WALL, FLOOR, STEPS, SAVING, EXITS };  // What a tile of the minimap is,
enum { NOTHING, CLOSED, OPENED, DOORWAY };         // and what is on it.

typedef struct {
  int chests, opened, direction;  // The direction: 0 up, 1 right, 2 down, 3 left.
  uint8_t tile[SIDE * SIDE], mark[SIDE * SIDE];
} Snapshot;

// The walls of the map the party is on, and which parts can be walked to.
static struct {
  int map, width, height, layers;
  uint32_t table, events;
  uint8_t kind[2][MOST_SIDE * MOST_SIDE], kept[2 * MOST_SIDE * MOST_SIDE];  // Kept: by the first node of a part.
  uint32_t parent[2 * MOST_SIDE * MOST_SIDE];
} known;

static uint32_t find(uint32_t node) {
  while (known.parent[node] != node) known.parent[node] = known.parent[known.parent[node]], node = known.parent[node];
  return node;
}
static void join(uint32_t a, uint32_t b) { known.parent[find(a)] = find(b); }
static uint32_t node(int layer, int x, int y) { return (uint32_t)((layer * known.height + y) * known.width + x); }
static int free_tile(int layer, int x, int y) { return x >= 0 && y >= 0 && x < known.width && y < known.height && known.kind[layer][y * known.width + x] != BLOCKED; }

static int kind_of(uint32_t wall) {
  if (wall == 1 || wall == 7 || (wall >= 0x20 && wall < 0x40)) return BLOCKED;
  if (wall == 0x13) return SAVE;
  if (known.layers == 2 && (wall == 2 || wall == 3)) return STAIRS;
  return wall >= 0x40 && wall < 0x50 ? EXIT : FREE;
}

static void read_walls(uint32_t field) {
  uint32_t table = word(field + WALLS), tiles = (uint32_t)(known.width * known.height), layer[2] = {word(table), known.layers == 2 ? word(table + 4) : 0};
  for (int l = 0; l < known.layers; l++) {
    if (!layer[l]) memset(known.kind[l], BLOCKED, tiles);
    else for (uint32_t i = 0; i < tiles; i++) known.kind[l][i] = (uint8_t)kind_of(byte(layer[l] + i));
  }
  memset(known.kept, 0, sizeof known.kept);
  for (uint32_t i = 0; i < 2 * tiles; i++) known.parent[i] = i;
  for (int l = 0; l < known.layers; l++) for (int y = 0; y < known.height; y++) for (int x = 0; x < known.width; x++) {
    if (!free_tile(l, x, y)) continue;
    if (free_tile(l, x + 1, y)) join(node(l, x, y), node(l, x + 1, y));
    if (free_tile(l, x, y + 1)) join(node(l, x, y), node(l, x, y + 1));
    if (known.kind[l][y * known.width + x] != STAIRS) continue;
    int to = byte(layer[l] + (uint32_t)(y * known.width + x)) == 2;
    if (to != l && free_tile(to, x, y)) join(node(l, x, y), node(to, x, y));
  }
  for (int l = 0; l < known.layers; l++) for (uint32_t i = 0; i < tiles; i++) if (known.kind[l][i] == SAVE) known.kept[find((uint32_t)l * tiles + i)] = 1;
}

// The part of the map around this tile can be walked to: its neighbors too.
static void keep_around(int layer, int x, int y) {
  static const int around[5][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (int n = 0; n < 5; n++) if (free_tile(layer, x + around[n][0], y + around[n][1])) known.kept[find(node(layer, x + around[n][0], y + around[n][1]))] = 1;
}
static int is_kept(int layer, int x, int y) { return free_tile(layer, x, y) && known.kept[find(node(layer, x, y))]; }

static int player(uint32_t field, int *x, int *y, int *layer) {
  uint32_t object = 0;
  for (uint32_t i = 0; i < OBJECTS_MOST && !object; i++) if (word(field + OBJECTS + i * OBJECT_BYTES) == PLAYER) object = field + OBJECTS + i * OBJECT_BYTES;
  if (!object) {
    uint32_t followed = word(field + FOLLOWED);
    object = field + OBJECTS + (followed < OBJECTS_MOST ? followed : 0) * OBJECT_BYTES;
  }
  *x = (int)word(object + OBJECT_X), *y = (int)word(object + OBJECT_Y), *layer = (int)word(object + OBJECT_LAYER);
  if (*layer < 0 || *layer >= known.layers) *layer = 0;
  return *x >= 0 && *x < known.width && *y >= 0 && *y < known.height;
}

static void put_mark(Snapshot *s, int x, int y, int what) {
  if (x >= 0 && x < SIDE && y >= 0 && y < SIDE && (what != DOORWAY || !s->mark[y * SIDE + x])) s->mark[y * SIDE + x] = (uint8_t)what;
}

// The chests and the doors: the ground by them can be walked to, and the chests are counted.
static void read_events(uint32_t field, Snapshot *s, int x, int y, int layer) {
  uint32_t count = word(field + EVENT_COUNT), events = word(field + EVENTS);
  if (!events || count > MOST_EVENTS) return;
  for (uint32_t i = 0; i < count; i++) {
    uint32_t event = word(events + 4 * i);
    if (!event) continue;
    int kind = (int)byte(event + EVENT_KIND), ex = (int)byte(event + EVENT_X), ey = (int)byte(event + EVENT_Y);
    if (ex >= known.width || ey >= known.height) continue;
    if (kind == CHEST) {
      uint32_t flag = byte(event + EVENT_FLAG);
      int open = word(field + CHESTS + flag / 32 * 4) >> flag % 32 & 1, on = (int)byte(event + EVENT_LAYER) < known.layers ? (int)byte(event + EVENT_LAYER) : 0;
      keep_around(on, ex, ey);
      s->chests++, s->opened += open;
      if (on == layer) put_mark(s, ex - x + HALF, ey - y + HALF, open ? OPENED : CLOSED);
    } else if (kind == DOOR) {
      int across = (int8_t)byte(event + EVENT_ACROSS), down = (int8_t)byte(event + EVENT_DOWN);
      for (int l = 0; l < known.layers; l++) keep_around(l, ex, ey);
      if (across < 1 || across > 8) across = 1;
      if (down < 1 || down > 8) down = 1;
      for (int dy = 0; dy < down; dy++) for (int dx = 0; dx < across; dx++) put_mark(s, ex + dx - x + HALF, ey + dy - y + HALF, DOORWAY);
    }
  }
}

static int seen_as(int layer, int x, int y) {
  if (x < 0 || y < 0 || x >= known.width || y >= known.height) return VOID;
  int kind = known.kind[layer][y * known.width + x];
  if (kind != BLOCKED) return !is_kept(layer, x, y) ? VOID : kind == STAIRS ? STEPS : kind == SAVE ? SAVING : kind == EXIT ? EXITS : FLOOR;
  for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (is_kept(layer, x + dx, y + dy)) return WALL;  // Only where it borders the ground.
  return VOID;
}

// --- The picture: a parchment frame, a sepia map with soft edges, a red arrow and a yellow triangle for each way out. ---
#define RGB(r, g, b) ((uint32_t)(r) << 24 | (uint32_t)(g) << 16 | (uint32_t)(b) << 8 | 255)
static const uint32_t FRAME_OUT = RGB(64, 50, 36), FRAME = RGB(240, 230, 202), FRAME_IN = RGB(150, 122, 86), INK = RGB(92, 64, 36), CHEST_CLOSED = RGB(246, 196, 40), CHEST_OPEN = RGB(150, 120, 70),
                      CHEST_EDGE = RGB(90, 50, 20), HERE = RGB(224, 28, 28), HERE_EDGE = RGB(255, 235, 220), WAY = RGB(255, 216, 40), WAY_EDGE = RGB(110, 80, 10);
static const uint8_t colors[6][3] = {{128, 116, 96}, {104, 78, 52}, {206, 188, 150}, {190, 156, 104}, {150, 190, 120}, {206, 188, 150}};  // Void, wall, floor, steps, save point, way out.
// In dots of a screen of 720 lines.
enum { CELL = 11, UNIT = 2, BORDER = 4 * UNIT, SCALE = 3, MARGIN = 18, MAP_SIZE = SIDE * CELL, WIDE = MAP_SIZE + 2 * BORDER, STRIP = 7 * SCALE, HIGH = MAP_SIZE + STRIP + 2 * BORDER, KEPT = 3 };
static struct { GX2Texture texture; uint32_t used; } pictures[KEPT];  // The GPU may still be at the last ones.
static uint32_t *dots, pitch;                                        // Of the one being made.
uint32_t video_frame_count(void);

static void fill(int x, int y, int width, int height, uint32_t color) {
  for (int j = y < 0 ? 0 : y; j < y + height && j < HIGH; j++) for (int i = x < 0 ? 0 : x; i < x + width && i < WIDE; i++) dots[(uint32_t)j * pitch + (uint32_t)i] = color;
}

static void write_count(int x, int y, const char *text) {  // Letters of 3 x 5.
  static const char *const glyphs[] = {"#### ## ## ####", " # ##  #  # ###", "###  #####  ###", "###  ####  ####", "# ## ####  #  #", "####  ###  ####", "####  #### ####", "###  #  #  #  #", "#### ##### ####", "#### ####  ####", "  #  # # #  #  "};
  for (; *text; text++, x += 4 * SCALE) {
    const char *glyph = glyphs[*text == '/' ? 10 : *text - '0'];
    for (int i = 0; i < 15; i++) if (glyph[i] == '#') fill(x + i % 3 * SCALE, y + i / 3 * SCALE, SCALE, SCALE, INK);
  }
}

// It points in a direction, `radius` dots from its middle to its tip.
static void triangle(float cx, float cy, float radius, int direction, uint32_t color) {
  int reach = (int)(radius * 1.2f) + 1;
  for (int j = -reach; j <= reach; j++) for (int i = -reach; i <= reach; i++) {
    float wx = ((float)i + 0.5f) / radius, wy = ((float)j + 0.5f) / radius, x = direction == 0 ? wx : direction == 1 ? wy : direction == 2 ? -wx : -wy;
    float y = direction == 0 ? wy : direction == 1 ? -wx : direction == 2 ? -wy : wx;
    if (y >= -1 && y <= 0.8f && x <= 0.9f * (y + 1) / 1.8f && x >= -0.9f * (y + 1) / 1.8f) fill((int)cx + i, (int)cy + j, 1, 1, color);
  }
}

// Each dot has the colors of the four tiles around it, by how near each is, so that edges are soft.
static void draw_ground(const Snapshot *s) {
  static int near[CELL];  // How much of the tile after, of 256, at each dot between the middles of two.
  if (!near[CELL - 1]) for (int i = 0; i < CELL; i++) {
    float t = ((float)i + 0.5f) / CELL;
    near[i] = (int)(256 * t * t * (3 - 2 * t));
  }
  for (int y = 0; y < MAP_SIZE; y++) {
    int from = y - CELL / 2, j0 = from < 0 ? 0 : from / CELL, j1 = from < 0 ? 0 : j0 + 1 < SIDE ? j0 + 1 : j0, v = near[(from + CELL) % CELL];
    uint32_t *out = dots + (uint32_t)(BORDER + y) * pitch + BORDER;
    for (int x = 0; x < MAP_SIZE; x++) {
      int left = x - CELL / 2, i0 = left < 0 ? 0 : left / CELL, i1 = left < 0 ? 0 : i0 + 1 < SIDE ? i0 + 1 : i0, u = near[(left + CELL) % CELL], sum[3];
      const uint8_t *a = colors[s->tile[j0 * SIDE + i0]], *b = colors[s->tile[j0 * SIDE + i1]], *c = colors[s->tile[j1 * SIDE + i0]], *d = colors[s->tile[j1 * SIDE + i1]];
      for (int k = 0; k < 3; k++) sum[k] = a == b && b == c && c == d ? a[k] : ((a[k] * (256 - u) + b[k] * u) * (256 - v) + (c[k] * (256 - u) + d[k] * u) * v) >> 16;
      out[x] = RGB(sum[0], sum[1], sum[2]);
    }
  }
}

static int new_picture(GX2Texture *t) {
  *t = (GX2Texture){.surface = {.dim = GX2_SURFACE_DIM_TEXTURE_2D, .width = WIDE, .height = HIGH, .depth = 1, .mipLevels = 1,
                                .format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, .use = GX2_SURFACE_USE_TEXTURE, .tileMode = GX2_TILE_MODE_LINEAR_ALIGNED},
                    .viewNumMips = 1, .viewNumSlices = 1, .compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A)};
  GX2CalcSurfaceSizeAndAlignment(&t->surface);
  if (!(t->surface.image = memalign(t->surface.alignment, t->surface.imageSize))) return 0;
  GX2InitTextureRegs(t);
  return 1;
}

static void draw(const Snapshot *s, GX2Texture *t) {
  dots = t->surface.image, pitch = t->surface.pitch;
  int high = s->chests ? HIGH : HIGH - STRIP;
  fill(0, 0, WIDE, HIGH, FRAME);
  fill(0, 0, WIDE, UNIT, FRAME_OUT), fill(0, high - UNIT, WIDE, UNIT, FRAME_OUT), fill(0, 0, UNIT, high, FRAME_OUT), fill(WIDE - UNIT, 0, UNIT, high, FRAME_OUT);
  fill(BORDER - UNIT, BORDER - UNIT, MAP_SIZE + 2 * UNIT, MAP_SIZE + 2 * UNIT, FRAME_IN);
  draw_ground(s);
  for (int i = 0; i < SIDE * SIDE; i++) {
    int left = BORDER + i % SIDE * CELL, top = BORDER + i / SIDE * CELL;
    if (s->mark[i] == DOORWAY || s->tile[i] == EXITS) {
      triangle(left + CELL / 2.0f, top + CELL * 0.6f, CELL * 0.62f, 0, WAY_EDGE), triangle(left + CELL / 2.0f, top + CELL * 0.6f, CELL * 0.46f, 0, WAY);
    } else if (s->mark[i]) {
      fill(left, top, CELL, CELL, CHEST_EDGE), fill(left + UNIT, top + UNIT, CELL - 2 * UNIT, CELL - 2 * UNIT, s->mark[i] == CLOSED ? CHEST_CLOSED : CHEST_OPEN);
    }
  }
  float middle = BORDER + MAP_SIZE / 2.0f;  // The player, looking where they walk.
  triangle(middle, middle, CELL * 0.8f, s->direction, HERE_EDGE), triangle(middle, middle, CELL * 0.62f, s->direction, HERE);
  if (s->chests) {
    char count[16];
    int at = BORDER + MAP_SIZE + 2 * UNIT, left = BORDER + SCALE;
    snprintf(count, sizeof count, "%d/%d", s->opened, s->chests);
    fill(left - UNIT, at - UNIT, 5 * SCALE + 2 * UNIT, 5 * SCALE + 2 * UNIT, CHEST_EDGE), fill(left, at, 5 * SCALE, 5 * SCALE, s->opened == s->chests ? CHEST_OPEN : CHEST_CLOSED);
    write_count(left + 7 * SCALE, at, count);
  }
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE, t->surface.image, t->surface.imageSize);
}

void minimap_frame(uint32_t game, int on) {
  static Snapshot shown;
  static int current = -1, last_x, last_y, last_layer, direction;
  uint32_t field = game + FIELD, frame = video_frame_count();
  // As the game itself asks before it lets the player walk: no menu, no one speaking and no scene.
  if (!on || word(game + MODE) != ON_MAP || word(game + NEXT_MODE) != ON_MAP || word(field + STATE) || word(field + MENU_STATE) || (int)word(field + EVENT_RUNNING) != NO_EVENT) return;
  int width = (int)word(field + MAP_WIDTH), height = (int)word(field + MAP_HEIGHT), map = (int)word(field + MAP), layers = word(field + MAP_FLAGS) & SECOND_WALLS ? 2 : 1, x, y, layer;
  uint32_t table = word(field + WALLS), events = word(field + EVENTS);
  if (width < 1 || width > MOST_SIDE || height < 1 || height > MOST_SIDE || !table) return;
  int fresh = map != known.map || width != known.width || height != known.height || layers != known.layers || table != known.table || events != known.events;
  if (fresh) {
    known.map = map, known.width = width, known.height = height, known.layers = layers, known.table = table, known.events = events;
    read_walls(field);
  }
  if (!player(field, &x, &y, &layer)) return;
  if (!fresh && (x != last_x || y != last_y) && abs(x - last_x) + abs(y - last_y) <= 2) {
    direction = abs(x - last_x) > abs(y - last_y) ? (x > last_x ? 1 : 3) : (y > last_y ? 2 : 0);
  }
  if (fresh || current < 0 || x != last_x || y != last_y || layer != last_layer || frame % 16 == 0) {  // Now and then also for the chests.
    Snapshot next;
    memset(&next, 0, sizeof next);
    next.direction = direction;
    keep_around(layer, x, y);
    read_events(field, &next, x, y, layer);
    for (int i = 0; i < SIDE * SIDE; i++) next.tile[i] = (uint8_t)seen_as(layer, x + i % SIDE - HALF, y + i / SIDE - HALF);
    if (fresh) log_line("minimap: map %d, %d x %d, %d of %d chests, at %d %d", map, width, height, next.opened, next.chests, x, y);
    if (current < 0 || memcmp(&next, &shown, sizeof next)) {
      int to = (current + 1) % KEPT;
      if (pictures[to].texture.surface.image && frame - pictures[to].used < KEPT) return;
      if (!pictures[to].texture.surface.image && !new_picture(&pictures[to].texture)) return;
      draw(&next, &pictures[to].texture);
      shown = next, current = to;
    }
    last_x = x, last_y = y, last_layer = layer;
  }
  float high = shown.chests ? HIGH : HIGH - STRIP;
  pictures[current].used = frame;
  gx_picture(&pictures[current].texture, g_fn_80019794() - (WIDE + MARGIN) / 1.5f, MARGIN / 1.5f, WIDE / 1.5f, high / 1.5f, 0, 0, 1, high / HIGH);
}
