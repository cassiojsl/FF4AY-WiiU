#include <coreinit/cache.h>
#include <gx2/mem.h>
#include <gx2/state.h>
#include <gx2/surface.h>
#include <gx2/utils.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <whb/proc.h>
#include <whb/sdcard.h>

#include "gx/draw.h"
#include "gx/target.h"
#include "log.h"

static void flat(void) {  // C_MTXOrtho(0, 456, 0, 640, 0, 10)
  static const float to[4][4] = {{2 / 640.0f, 0, 0, -1}, {0, -2 / 456.0f, 0, 1}, {0, 0, -0.1f, -1}, {0, 0, 0, 1}}, same[3][4] = {{1}, {0, 1}, {0, 0, 1}};
  memcpy(draw_state.projection, to, sizeof to), memcpy(draw_state.position, same, sizeof same);
}

static void quad_with(float x, float y, float w, float h, float z, uint32_t color, const GX2Texture *texture, const GX2Sampler *sampler) {
  Vertex v[4] = {{.x = x, .y = y}, {.x = x + w, .y = y, .s = 1}, {.x = x + w, .y = y + h, .s = 1, .t = 1}, {.x = x, .y = y + h, .t = 1}};
  for (int i = 0; i < 4; i++) v[i].z = z, *(uint32_t *)v[i].color = color;
  draw_quads(v, 4, texture, sampler);
}
static void quad(float x, float y, float w, float h, float z, uint32_t color, const GX2Texture *texture) { quad_with(x, y, w, h, z, color, texture, 0); }

static GX2Texture t;
static void set_texture(void) {
  t = (GX2Texture) {.surface = {.dim = GX2_SURFACE_DIM_TEXTURE_2D, .width = 2, .height = 2, .depth = 1, .mipLevels = 1, .use = GX2_SURFACE_USE_TEXTURE,
                              .format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, .tileMode = GX2_TILE_MODE_LINEAR_ALIGNED},
                  .viewNumMips = 1, .viewNumSlices = 1, .compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A)};
  GX2CalcSurfaceSizeAndAlignment(&t.surface);
  GX2InitTextureRegs(&t);
  uint32_t *pixels = t.surface.image = memalign(t.surface.alignment, t.surface.imageSize);
  pixels[0] = 0xFF0000FF, pixels[1] = 0x00FF00FF, pixels[t.surface.pitch] = 0x0000FFFF, pixels[t.surface.pitch + 1] = 0xFFFFFFFF;
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE, pixels, t.surface.imageSize);
}

static void quarter(void) {
  quad(0, 0, 320, 228, 0, 0xFF0000FF, 0);
}

static void alpha(void) {
  draw_state.blend = 1, draw_state.alpha_above = 4;
  quad(0, 0, 640, 456, 0, 0x0000FFFF, 0);
  quad(0, 0, 320, 228, 0, 0xFF000080, 0);
  draw_state.blend = 0;
  quad(320, 0, 320, 228, 0, 0x00FF0004, 0), quad(0, 228, 320, 228, 0, 0x00FF0005, 0);
}

static void texture(void) {
  quad(0, 0, 640, 456, 0, 0xFFFFFF80, &t);
  quad(300, 218, 40, 20, 0, 0x808080FF, &t);
}

static void depth(void) {
  draw_state.depth_test = draw_state.depth_write = 1;  // Nearer is a greater z, from -10 to 0.
  quad(0, 0, 400, 456, -2, 0xFF0000FF, 0), quad(200, 0, 440, 456, -5, 0x00FF00FF, 0);
  quad(0, 228, 640, 228, -8, 0x0000FFFF, 0);
}

static void scissor(void) {
  target_scissor(160, 114, 320, 228);
  quad(0, 0, 640, 456, 0, 0xFFFFFFFF, 0);
  target_scissor(0, 0, 640, 456);
}

static void perspective(void) {  // 90 degrees, from 1 to 100.
  static const float deep[4][4] = {{1}, {0, 1}, {0, 0, -1 / 99.0f, -100 / 99.0f}, {0, 0, -1, 0}};
  memcpy(draw_state.projection, deep, sizeof deep);
}

static void behind(void) {  // A floor that passes under and behind the eye: only the lower half may change.
  perspective();
  Vertex floor[4] = {{.x = -50, .y = -2, .z = -50}, {.x = 50, .y = -2, .z = -50}, {.x = 50, .y = -2, .z = 50}, {.x = -50, .y = -2, .z = 50}};
  for (int i = 0; i < 4; i++) memset(floor[i].color, 255, 4);
  draw_quads(floor, 4, 0, 0);
}

static void fog(void) {
  perspective();
  draw_state.fog = 1, draw_state.fog_start = 10, draw_state.fog_end = 30, draw_state.fog_color[0] = 255;
  quad(-60, -60, 60, 120, -20, 0x0000FFFF, 0);  // Half way.
  quad(0, 0, 60, 60, -5, 0x0000FFFF, 0);        // Before it.
  quad(0, -60, 60, 60, -40, 0x0000FFFF, 0);     // Lost in it.
}

static void copied(void) {
  quad(0, 0, 320, 228, 0, 0xFF0000FF, 0), quad(0, 0, 40, 40, 0, 0xFFFFFFFF, 0);
  quad(320, 0, 320, 456, 0, 0x00FF00FF, 0);
  draw_state.clear_color[0] = draw_state.clear_color[1] = 0, draw_state.clear_color[2] = 255;
  const GX2Texture *copy = target_copy(0, 0, 320, 228, (void *)0x1000, 1);
  draw_state.blend = 1;  // The copy lets nothing through.
  quad(320, 228, 320, 228, 0, 0xFFFFFFFF, copy);
  draw_state.blend = 0, draw_state.clear_color[2] = 0;
}

static void copied_twice(void) {  // As the game does in each frame of its scenes.
  draw_state.blend = 1, draw_state.alpha_above = 4;
  quad(0, 0, 432, 240, 0, 0xFF0000FF, 0);
  target_copy(0, 0, 432, 240, (void *)0x2000, 1);
  quad(0, 0, 432, 240, 0, 0x0000FFFF, 0), quad(0, 0, 640, 456, 0, 0x000000FF, 0);
  quad(0, 0, 216, 240, 0, 0x00FF00FF, 0);
  const GX2Texture *copy = target_copy(0, 0, 432, 240, (void *)0x2000, 1);
  quad(0, 0, 432, 240, 0, 0xFFFFFFFF, copy), quad(0, 0, 640, 456, 0, 0x000000FF, 0);
  quad(0, 0, 640, 456, 0, 0xFFFFFFFF, copy);
}

static void zoomed(void) {  // The same as copied_twice in place, but made as large as the screen.
  target_scene(432, 240);
  quad(0, 0, 216, 240, 0, 0x00FF00FF, 0), quad(216, 0, 1, 240, 0, 0xFF0000FF, 0);
  const GX2Texture *copy = target_copy(0, 0, 432, 240, (void *)0x3000, 1);
  target_zoom(1, 1);  // The middle of the scene stays there, and a dot is three of ours.
  if (copy->surface.width != 1280 || copy->surface.height != 720) log_line("copy of %d x %d", (int)copy->surface.width, (int)copy->surface.height);
  quad(0, 0, 640, 456, 0, 0xFFFFFFFF, copy);
}

static void soft(void) {  // Made at 432 x 240, like the original: a line of one game pixel spreads when it is stretched.
  float across, down;
  target_original(&across, &down);
  target_zoom(across, down);
  quad(216, 0, 1, 240, 0, 0xFFFFFFFF, 0);
  const GX2Texture *copy = target_copy(0, 0, 432, 240, (void *)0x3000, 1);
  target_zoom(1, 1);
  if (copy->surface.width != 432 || copy->surface.height != 240) log_line("soft copy of %d x %d", (int)copy->surface.width, (int)copy->surface.height);
  GX2Sampler linear;
  GX2InitSampler(&linear, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_LINEAR);
  quad_with(0, 0, 640, 456, 0, 0xFFFFFFFF, copy, &linear);
}

static void wide(void) { quad(0, 0, 320, 228, 0, 0xFF0000FF, 0); }
// The small square is for Cemu: after its notices, it only sets the scissor again if that changes, and what is drawn next is
// cut to the notice. Clearing alone, frame after frame, never changes it.
static void cleared(void) { draw_state.clear_color[1] = 255, quad(100, 100, 5, 5, 0, 0xFF0000FF, 0); }

// Twice, so that the first leaves nothing behind for the second.
static void show(const char *name, void (*scene)(void)) {
  char path[256];
  snprintf(path, sizeof path, "%s/ff4tay-%s.bmp", WHBGetSdCardMountPath(), name);
  for (int i = 0; i < 2; i++) {
    draw_state = (DrawState){.s_scale = 1, .t_scale = 1, .alpha_above = -1, .depth_compare = 3};
    flat();
    scene();
    if (i == 1) target_capture(path);
    target_present(1);
    target_swap(0);
  }
}

int main(void) {
  WHBProcInit();
  log_open();
  GX2Init(0);
  if (!target_open(0)) log_line("no memory");
  set_texture();
  show("quarter", quarter);
  show("alpha", alpha);
  show("texture", texture);
  show("depth", depth);
  show("scissor", scissor);
  show("behind", behind);
  show("fog", fog);
  show("copied", copied);
  target_close();
  if (!target_open(1)) log_line("no memory for the second");
  show("wide", wide);
  show("copied-wide", copied);
  show("copied-twice", copied_twice);
  show("cleared", cleared);
  show("zoomed", zoomed);
  show("soft", soft);
  log_line("draw: done");
  while (WHBProcIsRunning()) {}
  target_close();
  GX2Shutdown();
  WHBProcShutdown();
  return 0;
}
