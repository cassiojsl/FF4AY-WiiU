// Adapted from ff4tay-recomp's bestiary.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
#include "mods/pictures.h"

#include <gx2/enum.h>
#include <gx2/mem.h>
#include <gx2/surface.h>
#include <gx2/utils.h>
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gx/gx.h"
#include "gx/texture_decode.h"
#include "log.h"

// A file is a list of offsets: first a TPL of 8-bit dots with 256 colors, compressed, and then other palettes, of 16 red, green and blue,
// that take the place of the first 16 colors. The characters' are sheets of poses.
enum { KEPT = 8, SIDE = 256, COLORS = 256, SPARES = 16, POSE_AT = 1, POSE_WIDTH = 16, POSE_HEIGHT = 24, MOST_BYTES = 1 << 20 };
static struct { int picture, palette, tried; uint32_t used; GX2Texture texture; } kept[KEPT];

uint64_t g_fn_80045CD4(char *game, const char *name, int kind);  // Reads a file: where it is, and its size.
void g_fn_800118B0(uint32_t *memory);                            // Gives such memory back.
uint32_t video_frame_count(void);

static uint32_t big(const uint8_t *at, int bytes) {
  uint32_t value = 0;
  while (bytes--) value = value << 8 | *at++;
  return value;
}

// Nintendo's LZ, types 0x10 and 0x11. Returns what it unpacks to, or 0 if it is not right.
static uint8_t *unpack(const uint8_t *from, uint32_t size, uint32_t *out_size) {
  if (size < 4 || (*from != 0x10 && *from != 0x11)) return 0;
  uint32_t wanted = from[1] | from[2] << 8 | from[3] << 16, at = 4, used = 0;
  int kind = *from, right = 1;
  uint8_t *out = wanted && wanted <= MOST_BYTES ? memalign(32, wanted) : 0;
  while (out && right && used < wanted) {
    if (at >= size) break;
    int flags = from[at++];
    for (int bit = 0x80; bit && right && used < wanted; bit >>= 1) {
      if (at >= size) { right = 0; break; }
      if (!(flags & bit)) { out[used++] = from[at++]; continue; }
      if (at + 2 > size) { right = 0; break; }
      uint32_t length = from[at] >> 4;
      if (kind == 0x10) length += 3;
      else if (length > 1) length++;
      else {
        if (at + (length ? 4 : 3) > size) { right = 0; break; }
        if (!length) length = ((from[at] & 15u) << 4 | from[at + 1] >> 4) + 0x11, at++;
        else length = ((from[at] & 15u) << 12 | (uint32_t)from[at + 1] << 4 | from[at + 2] >> 4) + 0x111, at += 2;
      }
      uint32_t back = ((from[at] & 15u) << 8 | from[at + 1]) + 1;
      at += 2;
      if (back > used) { right = 0; break; }
      for (; length && used < wanted; length--, used++) out[used] = out[used - back];
    }
  }
  if (!out || used < wanted) return free(out), (uint8_t *)0;
  *out_size = wanted;
  return out;
}

static int make(GX2Texture *t, const uint8_t *tpl, uint32_t size, const uint8_t *spare) {
  uint16_t colors[COLORS] = {0};
  if (size < 20) return 0;
  uint32_t image = big(tpl + 12, 4), palette = big(tpl + 16, 4);
  if (image > size - 12 || !palette || palette > size - 12) return 0;
  uint32_t height = big(tpl + image, 2), width = big(tpl + image + 2, 2), at = big(tpl + image + 8, 4), count = big(tpl + palette, 2), from = big(tpl + palette + 8, 4);
  if (!width || !height || width > SIDE || height > SIDE || big(tpl + image + 4, 4) != TEXTURE_CI8 || big(tpl + palette + 4, 4) != PALETTE_RGB5A3) return 0;
  if (count > COLORS || from > size || 2 * count > size - from || at > size || texture_bytes(TEXTURE_CI8, width, height) > size - at) return 0;
  for (uint32_t i = 0; i < count; i++) colors[i] = (uint16_t)big(tpl + from + 2 * i, 2);
  for (int i = 0; spare && i < SPARES; i++) {
    if (colors[i] & 0x8000) colors[i] = (uint16_t)(0x8000 | spare[3 * i] >> 3 << 10 | spare[3 * i + 1] >> 3 << 5 | spare[3 * i + 2] >> 3);
  }
  *t = (GX2Texture){.surface = {.dim = GX2_SURFACE_DIM_TEXTURE_2D, .width = width, .height = height, .depth = 1, .mipLevels = 1,
                                .format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, .use = GX2_SURFACE_USE_TEXTURE, .tileMode = GX2_TILE_MODE_LINEAR_ALIGNED},
                    .viewNumMips = 1, .viewNumSlices = 1, .compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A)};
  GX2CalcSurfaceSizeAndAlignment(&t->surface);
  if (!(t->surface.image = memalign(t->surface.alignment, t->surface.imageSize))) return 0;
  texture_decode(TEXTURE_CI8, tpl + at, width, height, colors, PALETTE_RGB5A3, t->surface.image, t->surface.pitch);
  GX2InitTextureRegs(t);
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE, t->surface.image, t->surface.imageSize);
  return 1;
}

static void load(char *game, GX2Texture *t, int picture, int palette) {
  char name[32];
  snprintf(name, sizeof name, picture >= CHARACTERS_FROM ? "ply/btlply_%d" : "ene/ene_%d", picture >= CHARACTERS_FROM ? picture - CHARACTERS_FROM : picture);
  uint64_t found = g_fn_80045CD4(game, name, 0);
  uint32_t memory[2] = {(uint32_t)(found >> 32), (uint32_t)found}, size = memory[1], tpl_size = 0;
  const uint8_t *file = (const uint8_t *)memory[0];
  uint32_t first = file && size >= 4 ? big(file, 4) : 0, spare = palette > 0 && (uint32_t)palette < first / 4 ? big(file + 4 * palette, 4) : 0;
  uint8_t *tpl = first >= 4 && first < size ? unpack(file + first, size - first, &tpl_size) : 0;
  if (spare > size || size - spare < SPARES * 3) spare = 0;
  if (!tpl || !make(t, tpl, tpl_size, spare ? file + spare : 0)) log_line("no picture %s", name);
  free(tpl);
  if (file) g_fn_800118B0(memory);
}

void picture_show(char *game, int picture, int palette, int x, int y, int width, int height) {
  int at = -1;
  uint32_t frame = video_frame_count();
  if (picture < 0) return;
  for (int i = 0; i < KEPT; i++) if (kept[i].tried && kept[i].picture == picture && kept[i].palette == palette) at = i;
  if (at < 0) {
    at = 0;
    for (int i = 1; i < KEPT; i++) if (kept[i].used < kept[at].used) at = i;
    if (kept[at].tried && frame - kept[at].used < 3) return;  // The GPU may still be at it.
    free(kept[at].texture.surface.image);
    memset(&kept[at], 0, sizeof kept[at]);
    kept[at].picture = picture, kept[at].palette = palette, kept[at].tried = 1;
    load(game, &kept[at].texture, picture, palette);
  }
  kept[at].used = frame;
  const GX2Texture *t = &kept[at].texture;
  if (!t->surface.image) return;
  int pose = picture >= CHARACTERS_FROM, from = pose ? POSE_AT : 0;
  float across = pose ? POSE_WIDTH : t->surface.width, down = pose ? POSE_HEIGHT : t->surface.height;
  if (from + across > t->surface.width || from + down > t->surface.height) return;
  float fits = width / across < height / down ? width / across : height / down, size = fits >= 2 ? 2 : fits;
  gx_picture(t, x + (width - across * size) / 2, y + (height - down * size) / 2, across * size, down * size, (float)from / t->surface.width, (float)from / t->surface.height,
             (from + across) / t->surface.width, (from + down) / t->surface.height);
}
