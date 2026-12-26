#include <coreinit/memdefaultheap.h>
#include <gx2/state.h>
#include <malloc.h>
#include <string.h>
#include <whb/proc.h>

#include "gx/texture_decode.h"
#include "gx/textures.h"
#include "log.h"

static int failed;
#define IS(got, want) do { long g = (long)(got), w = (long)(want); if (g != w) failed = 1, log_line("line %d: %ld, not %ld", __LINE__, g, w); } while (0)

// What GXInitTexObj, GXInitTexObjCI and GXInitTexObjLOD leave behind.
static void object(uint32_t to[8], const void *image, uint32_t width, uint32_t height, uint32_t format, uint32_t s, uint32_t t, int smooth, uint32_t palette) {
  memset(to, 0, 32);
  to[0] = s | t << 2 | (smooth ? 0x90 : 0);
  to[2] = (width - 1) | (height - 1) << 10 | (format & 15) << 20;
  to[3] = (uint32_t)image >> 5 & 0xFFFFFF;
  to[5] = format, to[6] = palette;
}

static const GX2Texture *use(const uint32_t of[8]) {
  const GX2Sampler *sampler;
  float w, h;
  textures_load(of);
  return textures_current(0, &sampler, &w, &h);
}

static uint32_t pixel(const GX2Texture *t, uint32_t x, uint32_t y) { return t ? ((uint32_t *)t->surface.image)[y * t->surface.pitch + x] : 0xBAD; }

// The filter as the game asks for it.
static int soft = 1, pixels;
static uint32_t letters = ~0u;
int settings_soft(void) { return soft; }
int settings_pixel(void) { return pixels; }
int font_has(uint32_t address) { return address == letters; }
int font_has_smooth(uint32_t address) { (void)address; return 0; }
uint8_t *letters_unpack_large(void) { return 0; }

int main(void) {
  WHBProcInit();
  log_open();
  GX2Init(0);
  uint32_t o[8], p[3] = {0};
  const GX2Sampler *sampler = 0;
  float width = 0, height = 0;
  IS(textures_current(0, &sampler, &width, &height), 0);

  uint8_t *image = memalign(32, 32 * 32);
  memset(image, 0x40, 32 * 32);
  object(o, image, 24, 16, TEXTURE_I8, 0, 1, 0, 0);
  textures_load(o);
  const GX2Texture *first = textures_current(0, &sampler, &width, &height);
  IS(width, 24); IS(height, 16); IS(first != 0, 1);
  IS(first->surface.width, 24); IS(first->surface.height, 16);
  IS(pixel(first, 23, 15), 0x40404040);
  GX2Sampler want;
  GX2InitSampler(&want, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_POINT);
  GX2InitSamplerClamping(&want, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_CLAMP_MODE_WRAP, GX2_TEX_CLAMP_MODE_CLAMP);
  IS(memcmp(sampler, &want, sizeof want), 0);

  // The same image with other settings is the same texture, and only the sampler differs.
  object(o, image, 24, 16, TEXTURE_I8, 2, 0, 1, 0);
  textures_load(o);
  IS(textures_current(0, &sampler, &width, &height) == first, 1);
  GX2InitSampler(&want, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_LINEAR);
  GX2InitSamplerClamping(&want, GX2_TEX_CLAMP_MODE_MIRROR, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_CLAMP_MODE_CLAMP);
  IS(memcmp(sampler, &want, sizeof want), 0);

  // Changed in the middle of a frame: what was drawn before keeps the old picture.
  image[0] = 0x80;
  textures_changed(image - 32, 33);
  const GX2Texture *second = use(o);
  IS(second != first, 1); IS(pixel(second, 0, 0), 0x80808080); IS(pixel(first, 0, 0), 0x40404040);
  textures_changed(image + 24 * 16, 32), textures_changed(image - 32, 32);  // Only beside it.
  IS(use(o) == second, 1);

  // Changed without a word, between frames.
  textures_new_frame();
  memset(image, 0x20, 32 * 32);
  IS(pixel(use(o), 23, 15), 0x20202020);

  // Colors that change under the same image.
  uint16_t *colors = memalign(32, 32), *others = memalign(32, 32);
  for (int i = 0; i < 16; i++) colors[i] = 0xFC00, others[i] = 0x801F;
  memset(image, 0x33, 32 * 32);
  textures_changed(image, 32 * 32);
  p[0] = PALETTE_RGB5A3 << 10, p[1] = 0x64000000 | ((uint32_t)colors >> 5 & 0xFFFFFF), p[2] = 16 << 16;
  textures_load_palette(p, 5);
  object(o, image, 8, 8, TEXTURE_CI4, 0, 0, 0, 5);
  IS(pixel(use(o), 0, 0), (int)0xFF0000FF);
  p[1] = 0x64000000 | ((uint32_t)others >> 5 & 0xFFFFFF);
  textures_load_palette(p, 5);
  IS(pixel(use(o), 0, 0), 0x0000FFFF);
  others[3] = 0x83E0;
  textures_changed(others, 32);
  IS(pixel(use(o), 0, 0), 0x00FF00FF);
  textures_new_frame();
  others[3] = 0xFFFF;
  IS(pixel(use(o), 0, 0), (int)0xFFFFFFFF);

  // Without the filter all is sharp but the letters.
  soft = 0;
  object(o, image, 24, 16, TEXTURE_I8, 0, 0, 1, 0);
  for (int i = 0; i < 2; i++) {
    GX2InitSampler(&want, GX2_TEX_CLAMP_MODE_CLAMP, i ? GX2_TEX_XY_FILTER_MODE_LINEAR : GX2_TEX_XY_FILTER_MODE_POINT);
    textures_load(o);
    IS(textures_current(0, &sampler, &width, &height) != 0, 1);
    IS(memcmp(sampler, &want, sizeof want), 0);
    letters = (uint32_t)image & 0x1FFFFFFF;
  }
  // The pixel ones are midway: larger, with a little of the neighbors at the edges of their dots.
  memset(image, 0, 32 * 32);
  image[1] = 0x80;  // The second of the first row
  textures_changed(image, 32 * 32);
  pixels = 1;
  const GX2Texture *firm = use(o);
  IS(firm->surface.width, 48); IS(firm->surface.height, 32);
  IS(textures_current(0, &sampler, &width, &height) == firm, 1); IS(width, 24); IS(height, 16);
  IS(memcmp(sampler, &want, sizeof want), 0);
  IS(pixel(firm, 0, 0), 0); IS(pixel(firm, 1, 0), 0x10101010); IS(pixel(firm, 2, 0), 0x70707070); IS(pixel(firm, 3, 1), 0x62626262);
  IS(pixel(firm, 4, 0), 0x10101010); IS(pixel(firm, 5, 0), 0); IS(pixel(firm, 2, 2), 0x0E0E0E0E);
  // In a scene that goes into the distance, all are midway.
  object(o, image, 24, 16, TEXTURE_I8, 1, 1, 0, 0);
  textures_load(o);
  const GX2Texture *deep = textures_current(1, &sampler, &width, &height);
  GX2InitSampler(&want, GX2_TEX_CLAMP_MODE_WRAP, GX2_TEX_XY_FILTER_MODE_LINEAR);
  GX2InitSamplerXYFilter(&want, GX2_TEX_XY_FILTER_MODE_LINEAR, GX2_TEX_XY_FILTER_MODE_LINEAR, GX2_TEX_ANISO_RATIO_8_TO_1);
  GX2InitSamplerClamping(&want, GX2_TEX_CLAMP_MODE_WRAP, GX2_TEX_CLAMP_MODE_WRAP, GX2_TEX_CLAMP_MODE_CLAMP);
  IS(width, 24); IS(height, 16); IS(deep->surface.width, 48); IS(memcmp(sampler, &want, sizeof want), 0);
  object(o, image, 24, 16, TEXTURE_I8, 0, 0, 1, 0);
  soft = 1;
  IS(use(o)->surface.width, 24);
  letters = ~0u, pixels = 0;

  // More than it holds: those in use stay, the oldest go.
  enum { SIDE = 1024, BYTES = SIDE * SIDE / 2, MANY = 24 };
  uint8_t *large = memalign(32, BYTES + MANY * 32);
  const GX2Texture *kept[MANY];
  memset(large, 0x11, BYTES + MANY * 32);
  for (int i = 0; i < MANY; i++) {  // 96 MB in one frame.
    object(o, large + i * 32, SIDE, SIDE, TEXTURE_I4, 0, 0, 0, 0);
    kept[i] = use(o);
    IS(kept[i] != 0, 1);
  }
  for (int i = 0; i < MANY; i++) IS(pixel(kept[i], SIDE - 1, SIDE - 1), 0x11111111);
  textures_new_frame();
  object(o, large, SIDE, SIDE, TEXTURE_I4, 0, 0, 0, 0);
  IS(use(o) == kept[0], 1);
  for (int f = 0; f < 3; f++) textures_new_frame(), use(o);
  object(o, large + MANY * 32 - 16 * 32, SIDE, SIDE / 2, TEXTURE_I4, 0, 0, 0, 0);
  IS(use(o) != 0, 1);
  IS(textures_held() <= 64 << 20, 1);
  object(o, large, SIDE, SIDE, TEXTURE_I4, 0, 0, 0, 0);
  IS(use(o) == kept[0], 1);

  // A copy of the picture: it stands for that memory, which it never reaches, until the game writes there.
  static GX2Texture copy;
  uint8_t *target = memalign(32, 64 * 64 * 2);
  memset(target, 0, 64 * 64 * 2);
  object(o, target, 64, 64, TEXTURE_RGB565, 0, 0, 0, 0);
  textures_copied(target, 64 * 64 * 2, &copy);
  IS(use(o) == &copy, 1);
  textures_changed(target, 64 * 64 * 2);  // As the game does after each copy.
  textures_new_frame();
  IS(use(o) == &copy, 1);
  textures_changed(target + 64, 32);  // Something else was put there.
  IS(use(o) != &copy, 1);
  textures_copied(target, 64 * 64 * 2, &copy);
  IS(use(o) == &copy, 1);
  memset(target, 0xFF, 64 * 64 * 2);
  textures_changed(target, 64 * 64 * 2);
  IS(pixel(use(o), 63, 63), (int)0xFFFFFFFF);

  object(o, image, 8, 8, 7, 0, 0, 0, 0);  // No such format.
  IS(use(o), 0);
  IS(textures_reachable((void *)0x1FFFFFE0, 32), 1); IS(textures_reachable((void *)0x1FFFFFE0, 33), 0); IS(textures_reachable((void *)0x20000000, 1), 0);
  log_line(failed ? "textures: failed" : "textures: ok");
  while (WHBProcIsRunning()) {}
  GX2Shutdown();
  WHBProcShutdown();
  return 0;
}
