#include "textures.h"

#include <gx2/enum.h>
#include <gx2/mem.h>
#include <gx2/surface.h>
#include <gx2/utils.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

#include "os/letters.h"
#include "os/settings.h"
#include "texture_decode.h"
#include "vertices.h"

enum { MOST = 2048, MOST_BYTES = 64 << 20, REACH = 0x20000000, PALETTES = 32 };

typedef struct {
  uint32_t image, palette;  // Addresses. No palette is 0.
  uint16_t width, height, entries;
  uint8_t format, palette_format;
  uint32_t firm;  // Kept twice as large each way, half smoothed already. See firmer().
} Key;

typedef struct {
  Key key;
  uint32_t bytes, palette_bytes;  // What it takes in the game's memory. An entry without bytes is free, or waits to be.
  uint32_t used, sum;             // The last frame that drew with it, and what the image added up to then.
  volatile uint8_t changed;       // Other threads set it, and touch nothing else.
  GX2Texture texture;             // Has an image as long as it takes memory.
} Kept;

static Kept kept[MOST];
static struct { uint32_t address; uint16_t entries; uint8_t format; } palettes[PALETTES];
static uint32_t object[8], frame = 2, held;
static struct { uint32_t image, bytes, sum; const GX2Texture *texture; volatile uint8_t changed; } copies[4];
static int loaded;
static GX2Sampler sampler, sharp, far;  // As the game asks, without its smoothing, and for what goes into the distance.

int textures_reachable(const void *from, uint32_t bytes) { return (uint32_t)from < REACH && bytes <= REACH - (uint32_t)from; }
uint32_t textures_held(void) { return held; }
void textures_new_frame(void) { frame++; }

void textures_load(const uint32_t from[8]) {
  static const GX2TexClampMode wrap[] = {GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_CLAMP_MODE_WRAP, GX2_TEX_CLAMP_MODE_MIRROR, GX2_TEX_CLAMP_MODE_CLAMP};
  memcpy(object, from, sizeof object);
  loaded = 1;
  GX2TexXYFilterMode larger = object[0] & 0x10 ? GX2_TEX_XY_FILTER_MODE_LINEAR : GX2_TEX_XY_FILTER_MODE_POINT;
  GX2TexXYFilterMode smaller = object[0] & 0x80 ? GX2_TEX_XY_FILTER_MODE_LINEAR : GX2_TEX_XY_FILTER_MODE_POINT;
  GX2InitSampler(&sampler, GX2_TEX_CLAMP_MODE_CLAMP, larger);
  if (smaller != larger) GX2InitSamplerXYFilter(&sampler, larger, smaller, GX2_TEX_ANISO_RATIO_NONE);
  GX2InitSamplerClamping(&sampler, wrap[object[0] & 3], wrap[object[0] >> 2 & 3], GX2_TEX_CLAMP_MODE_CLAMP);
  GX2InitSampler(&sharp, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_POINT);
  GX2InitSamplerClamping(&sharp, wrap[object[0] & 3], wrap[object[0] >> 2 & 3], GX2_TEX_CLAMP_MODE_CLAMP);
  GX2InitSampler(&far, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_LINEAR);
  GX2InitSamplerXYFilter(&far, GX2_TEX_XY_FILTER_MODE_LINEAR, GX2_TEX_XY_FILTER_MODE_LINEAR, GX2_TEX_ANISO_RATIO_8_TO_1);
  GX2InitSamplerClamping(&far, wrap[object[0] & 3], wrap[object[0] >> 2 & 3], GX2_TEX_CLAMP_MODE_CLAMP);
}

void textures_load_palette(const uint32_t from[3], uint32_t name) {
  if (name >= PALETTES) {
    vertices_report("palette", name);
    return;
  }
  palettes[name].address = (from[1] & 0xFFFFFF) << 5;
  palettes[name].entries = from[2] >> 16;
  palettes[name].format = from[0] >> 10 & 3;
}

static int touches(uint32_t from, uint32_t bytes, uint32_t at, uint32_t size) { return from < at + size && at < from + bytes; }

void textures_changed(const void *from, uint32_t bytes) {
  for (int i = 0; i < 4; i++) {  // After each copy the game flushes just what was copied, which says nothing.
    if (copies[i].texture && touches((uint32_t)from, bytes, copies[i].image, copies[i].bytes) &&
        ((uint32_t)from != copies[i].image || bytes != copies[i].bytes)) copies[i].changed = 1;
  }
  for (Kept *k = kept; k < kept + MOST; k++) {
    if (k->bytes && (touches((uint32_t)from, bytes, k->key.image, k->bytes) || touches((uint32_t)from, bytes, k->key.palette, k->palette_bytes))) k->changed = 1;
  }
}

// 64 words from all over the image, and all of the palette, whose order counts too.
static uint32_t add_up(uint32_t at, uint32_t bytes, uint32_t palette_at, uint32_t palette_bytes) {
  const uint32_t *image = (const uint32_t *)at, *palette = (const uint32_t *)palette_at;
  uint32_t words = bytes / 4, step = words > 64 ? words / 64 : 1, sum = 0;
  if (step > 1) step |= 1;  // Odd, so that it does not keep to one column of the blocks.
  for (uint32_t i = 0; i < words; i += step) sum = sum * 31 + image[i];
  for (uint32_t i = 0; i < palette_bytes / 4; i++) sum = sum * 31 + palette[i];
  return sum;
}
static uint32_t sum_of(const Kept *k) { return add_up(k->key.image, k->bytes, k->key.palette, k->palette_bytes); }

void textures_copied(const void *to, uint32_t bytes, const GX2Texture *texture) {
  static uint32_t next;
  int at = -1;
  for (int i = 0; i < 4; i++) {
    if (copies[i].texture == texture || (copies[i].texture && copies[i].image == (uint32_t)to)) copies[i].texture = 0;
    if (at < 0 && !copies[i].texture) at = i;
  }
  if (at < 0) at = next++ % 4;
  copies[at].image = (uint32_t)to, copies[at].bytes = bytes, copies[at].sum = add_up((uint32_t)to, bytes, 0, 0);
  copies[at].changed = 0, copies[at].texture = texture;
}

// The copy at an address, if the game has not written there since.
static const GX2Texture *copy_at(uint32_t image) {
  for (int i = 0; i < 4; i++) {
    if (!copies[i].texture || copies[i].image != image) continue;
    if (!copies[i].changed && add_up(image, copies[i].bytes, 0, 0) == copies[i].sum) return copies[i].texture;
    copies[i].texture = 0;
  }
  return 0;
}

static void let_go(Kept *k) {
  held -= k->texture.surface.imageSize;
  free(k->texture.surface.image);
  k->bytes = 0;
  k->texture.surface.image = 0;
}

// Drawn with neither in this frame nor in the last.
static int idle(const Kept *k) { return k->used + 1 < frame; }

static Kept *oldest(void) {
  Kept *found = 0;
  for (Kept *k = kept; k < kept + MOST; k++) {
    if (k->texture.surface.image && idle(k) && (!found || k->used < found->used)) found = k;
  }
  return found;
}

static Kept *make(const Key *key, uint32_t bytes) {
  Kept *k = 0, *old;
  for (Kept *each = kept; each < kept + MOST; each++) {
    if (each->texture.surface.image && !each->bytes && idle(each)) let_go(each);
    if (!k && !each->texture.surface.image) k = each;
  }
  if (!k && (k = oldest())) let_go(k);
  if (!k) return 0;

  GX2Texture t = {.surface = {.dim = GX2_SURFACE_DIM_TEXTURE_2D, .width = key->width << key->firm, .height = key->height << key->firm, .depth = 1, .mipLevels = 1,
                              .format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, .use = GX2_SURFACE_USE_TEXTURE, .tileMode = GX2_TILE_MODE_LINEAR_ALIGNED},
                  .viewNumMips = 1, .viewNumSlices = 1, .compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A)};
  GX2CalcSurfaceSizeAndAlignment(&t.surface);
  while (held + t.surface.imageSize > MOST_BYTES && (old = oldest())) let_go(old);
  t.surface.image = memalign(t.surface.alignment, t.surface.imageSize);
  if (!t.surface.image) return 0;
  GX2InitTextureRegs(&t);
  held += t.surface.imageSize;
  k->key = *key, k->texture = t;
  k->palette_bytes = key->entries * 2, k->bytes = bytes;
  return k;
}

// Midway between smoothed and not. Each dot becomes four, and each of those takes a little of the neighbors on its side: with a quarter
// it would come out as plain smoothing does, with none almost sharp.
enum { TAKEN = 32 };  // Of 256
static uint32_t mixed(uint32_t dot, uint32_t other) {
  uint32_t two = 0xFF00FF;
  return (((dot & two) * (256 - TAKEN) + (other & two) * TAKEN) >> 8 & two) | (((dot >> 8 & two) * (256 - TAKEN) + (other >> 8 & two) * TAKEN) & ~two);
}
static int firmer(uint32_t *image, uint32_t width, uint32_t height, uint32_t pitch) {
  uint32_t *from = malloc(width * height * 4);
  if (!from) return 0;
  for (uint32_t y = 0; y < height; y++) memcpy(from + y * width, image + y * pitch, width * 4);
  for (uint32_t y = 0; y < height * 2; y++) {
    const uint32_t *row = from + y / 2 * width, *next = y & 1 ? (y / 2 + 1 < height ? row + width : row) : (y ? row - width : row);
    for (uint32_t x = 0; x < width * 2; x++) {
      uint32_t at = x / 2, beside = x & 1 ? (at + 1 < width ? at + 1 : at) : (at ? at - 1 : 0);
      image[y * pitch + x] = mixed(mixed(row[at], row[beside]), mixed(next[at], next[beside]));
    }
  }
  free(from);
  return 1;
}

// The smooth letters are drawn from a sheet of the same form with more dots, as they come out larger than on the Wii.
static const GX2Texture *large_letters(void) {
  static GX2Texture t;
  static int tried;
  if (tried) return t.surface.image ? &t : 0;
  tried = 1;
  t = (GX2Texture){.surface = {.dim = GX2_SURFACE_DIM_TEXTURE_2D, .width = LARGE, .height = LARGE, .depth = 1, .mipLevels = 1,
                               .format = GX2_SURFACE_FORMAT_UNORM_R8, .use = GX2_SURFACE_USE_TEXTURE, .tileMode = GX2_TILE_MODE_LINEAR_ALIGNED},
                   .viewNumMips = 1, .viewNumSlices = 1, .compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_R, GX2_SQ_SEL_R, GX2_SQ_SEL_R)};
  GX2CalcSurfaceSizeAndAlignment(&t.surface);
  uint8_t *dots = letters_unpack_large(), *image = dots ? memalign(t.surface.alignment, t.surface.imageSize) : 0;
  for (uint32_t i = 0; image && i < LARGE * LARGE / 2; i++) {
    uint8_t *to = image + i * 2 / LARGE * t.surface.pitch + i * 2 % LARGE;
    to[0] = (dots[i] >> 4) * 17, to[1] = (dots[i] & 15) * 17;
  }
  free(dots);
  if (!(t.surface.image = image)) return 0;
  GX2InitTextureRegs(&t);
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE, image, t.surface.imageSize);
  return &t;
}

static int decode(Kept *k) {
  GX2Surface *s = &k->texture.surface;
  k->changed = 0;  // First, so that a change in the meantime is not lost.
  k->sum = sum_of(k);
  if (!texture_decode(k->key.format, (const void *)k->key.image, k->key.width, k->key.height, (const uint16_t *)k->key.palette, k->key.palette_format, s->image, s->pitch)) return 0;
  if (k->key.firm && !firmer(s->image, k->key.width, k->key.height, s->pitch)) return 0;
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE, s->image, s->imageSize);
  return 1;
}

const GX2Texture *textures_current(int deep, const GX2Sampler **with, float *width, float *height) {
  if (!loaded) return 0;
  Key key;
  memset(&key, 0, sizeof key);  // Compared byte by byte.
  key.width = (object[2] & 0x3FF) + 1, key.height = (object[2] >> 10 & 0x3FF) + 1;
  key.image = (object[3] & 0xFFFFFF) << 5, key.format = object[5] & 15;
  if (key.format >= TEXTURE_CI4 && key.format <= TEXTURE_CI14) {
    if (object[6] >= PALETTES || !palettes[object[6]].address) {
      vertices_report("no palette", object[6]);
      return 0;
    }
    key.palette = palettes[object[6]].address, key.entries = palettes[object[6]].entries, key.palette_format = palettes[object[6]].format;
  }
  uint32_t bytes = texture_bytes(key.format, key.width, key.height);
  if (!bytes || !key.image) {
    vertices_report("texture format", key.format);
    return 0;
  }
  *with = &sampler, *width = key.width, *height = key.height;
  const GX2Texture *copy = copy_at(key.image);
  if (copy) return copy;
  // Not the letters: the smooth ones are made for smoothing, and the dots of the pixel ones do not fit those of the screen.
  const GX2Texture *large = font_has_smooth(key.image) && key.width == LARGE / 2 && key.height == LARGE / 2 ? large_letters() : 0;
  if (large) return large;
  key.firm = !settings_soft() && settings_pixel() && font_has(key.image);
  if (!settings_soft() && !font_has(key.image)) *with = &sharp;
  // The ground of a flight is made of pieces of one image, seen flat: more rows of dots than there is room for, which come and go as it moves.
  // Several are then taken together, but only that way, so that it stays sharp the other.
  if (!settings_soft() && deep) key.firm = 1, *with = &far;

  Kept *k = 0;
  for (Kept *each = kept; each < kept + MOST && !k; each++) {
    if (each->bytes && each->key.image == key.image && !memcmp(&each->key, &key, sizeof key)) k = each;
  }
  if (k && !k->changed && (k->used == frame || sum_of(k) == k->sum)) {
    k->used = frame;
    return &k->texture;
  }
  if (k && k->used == frame) k->bytes = 0, k = 0;  // Already drawn with: that has to stay as it was until the frame is done.
  if (!k) k = make(&key, bytes);
  if (!k || !decode(k)) {
    vertices_report("no texture", bytes);
    if (k) let_go(k);
    return 0;
  }
  k->used = frame;
  return &k->texture;
}
