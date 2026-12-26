#include "target.h"

#include <coreinit/cache.h>
#include <coreinit/memfrmheap.h>
#include <coreinit/memheap.h>
#include <coreinit/time.h>
#include <gx2/clear.h>
#include <gx2/context.h>
#include <gx2/display.h>
#include <gx2/enum.h>
#include <gx2/event.h>
#include <gx2/mem.h>
#include <gx2/registers.h>
#include <gx2/state.h>
#include <gx2/surface.h>
#include <gx2/swap.h>
#include <gx2/utils.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "draw.h"
#include "log.h"

// The Wii's picture buffer has 528 rows, of which the screen shows 456: as many times larger as the screen is.
enum { WIDTH = 1280, HEIGHT = 720, BUFFER_HEIGHT = 834, COPIES = 4, GAME_WIDTH = 640, GAME_HEIGHT = 456, PAD_WIDTH = 854, PAD_HEIGHT = 480 };

static GX2ColorBuffer color, screen;  // The second is the part of the first that is shown.
static GX2DepthBuffer depth;
static GX2ContextState *context;
static void *tv, *drc;
static uint32_t tv_size, drc_size;
static int away;
static float zoom_x = 1, zoom_y = 1;
static int left, across, reshaped, open, shown, hurry, black_now = -1;
static struct { float x, y, width, height, near, far; } viewport = {0, 0, GAME_WIDTH, GAME_HEIGHT, 0, 1};
static struct { uint32_t x, y, width, height; } scissor = {0, 0, GAME_WIDTH, GAME_HEIGHT};
typedef struct { uint32_t x, y, width, height; } Part;  // In pixels.
static int scene, scene_width;  // How many times larger than the game's a scene is drawn, or 0, and its width.
static int spilled;             // A scene was drawn over the bars at the sides.
static char capture[256];
static struct { const void *name; GX2ColorBuffer to; GX2Texture texture; uint32_t made; float scale, shift; int dot; } copies[COPIES];
static struct { GX2ColorBuffer to; GX2Texture texture; } found;  // See target_found.
static GX2ColorBuffer pad;    // The GamePad's picture, when it is not the TV's.
static int marking, lined;  // The picture's alpha is written; this frame has a scene with lines.
TargetWork target_work;

// The console has 32 MB made for pictures, many times as fast as the rest: painting the whole screen a dozen times a frame, as the game's
// scenes do, takes too long anywhere else. The HOME menu takes it, so what is there is kept aside meanwhile.
enum { PARTS = COPIES + 2 };
static struct { uint8_t *at; uint32_t bytes; } fast[PARTS];  // The picture, its depth, and one for each copy.
static uint8_t *aside;
static int slow;

// All at once and only once, before there is a HOME menu to open: it gives the memory back as if nobody had taken any, and what is
// taken then comes to lie over the picture. On the way out it is no longer ours to touch at all, so it is never given back either.
static void fast_open(uint32_t bytes, uint32_t alignment) {
  static int tried;
  for (int i = 0; i < PARTS && !tried; i++) {
    fast[i].at = MEMAllocFromFrmHeapEx(MEMGetBaseHeapHandle(MEM_BASE_HEAP_MEM1), bytes, alignment), fast[i].bytes = bytes;
    if (!fast[i].at) log_line("no fast memory for part %d, %lu bytes", i, (unsigned long)bytes);
  }
  tried = 1;
}
static void *fast_take(int part, uint32_t bytes) { return !slow && fast[part].at && bytes <= fast[part].bytes ? fast[part].at : 0; }
static int is_fast(const void *image) {
  for (int i = 0; i < PARTS; i++) if (image && image == fast[i].at) return 1;
  return 0;
}
static void give(void *image) { if (!is_fast(image)) free(image); }

static uint32_t fast_bytes(void) {
  uint32_t bytes = 0;
  for (int i = 0; i < PARTS; i++) if (fast[i].at) bytes += fast[i].bytes;
  return bytes;
}

int target_keep(void) {
  uint32_t bytes = fast_bytes(), at = 0;
  if (!open || !bytes || aside) return 1;
  if (!(aside = malloc(bytes))) return 0;
  for (int i = 0; i < PARTS; i++) {
    if (!fast[i].at) continue;
    DCInvalidateRange(fast[i].at, fast[i].bytes);
    memcpy(aside + at, fast[i].at, fast[i].bytes), at += fast[i].bytes;
  }
  return 1;
}

static void have_again(void) {
  uint32_t at = 0;
  for (int i = 0; aside && i < PARTS; i++) {
    if (!fast[i].at) continue;
    DCInvalidateRange(fast[i].at, fast[i].bytes);
    if (memcmp(fast[i].at, aside + at, fast[i].bytes)) {
      memcpy(fast[i].at, aside + at, fast[i].bytes);
      GX2Invalidate(GX2_INVALIDATE_MODE_CPU | GX2_INVALIDATE_MODE_TEXTURE, fast[i].at, fast[i].bytes);
    }
    at += fast[i].bytes;
  }
  free(aside), aside = 0;
}

// Where what the game draws goes: its x times sx after `from`, and not outside of `first` to `last`.
typedef struct { float sx, sy; int from, first, last; } Place;
static Place place(void) {
  // A dot of a scene is as many of ours each way, a whole number, or columns of other widths stand still while the scene moves by. That can
  // be more than the screen has: 432 dots of 3 are 1296, and 8 of ours are lost at each side.
  if (scene) return (Place){scene, scene, (WIDTH - scene_width * scene) / 2, 0, WIDTH};
  return (Place){zoom_x * across / GAME_WIDTH, zoom_y * HEIGHT / GAME_HEIGHT, left, left, left + across};
}

static void masks(void) { GX2SetTargetChannelMasks(marking ? GX2_CHANNEL_MASK_RGBA : GX2_CHANNEL_MASK_RGB, 0, 0, 0, 0, 0, 0, 0); }

static int within(int value, int least, int most) { return value < least ? least : value > most ? most : value; }

static Part part_of(uint32_t x, uint32_t y, uint32_t width, uint32_t height) {
  Place p = place();
  int x0 = within(p.from + (int)(x * p.sx + 0.5f), p.first, p.last), x1 = within(p.from + (int)((x + width) * p.sx + 0.5f), p.first, p.last);
  int y0 = within(y * p.sy + 0.5f, 0, BUFFER_HEIGHT), y1 = within((y + height) * p.sy + 0.5f, 0, BUFFER_HEIGHT);
  return (Part){x0, y0, x1 - x0, y1 - y0};
}

static void apply(void) {
  Place p = place();
  Part s = part_of(scissor.x, scissor.y, scissor.width, scissor.height);
  GX2SetViewport(p.from + viewport.x * p.sx, viewport.y * p.sy, viewport.width * p.sx, viewport.height * p.sy, viewport.near, viewport.far);
  GX2SetScissor(s.x, s.y, s.width, s.height);
}

void target_bind(void) {
  GX2SetContextState(context);
  apply();
}

void target_viewport(float x, float y, float width, float height, float near, float far) {
  viewport.x = x, viewport.y = y, viewport.width = width, viewport.height = height, viewport.near = near, viewport.far = far;
  if (open) apply();
}

void target_scissor(uint32_t x, uint32_t y, uint32_t width, uint32_t height) {
  scissor.x = x, scissor.y = y, scissor.width = width, scissor.height = height;
  if (open) apply();
}

void target_zoom(float x, float y) {
  if (x == zoom_x && y == zoom_y && !scene) return;
  zoom_x = x, zoom_y = y, scene = 0;
  if (open) apply();
}

void target_scene(uint32_t width, uint32_t height) {
  if (HEIGHT % height) {
    target_zoom((float)GAME_WIDTH / width, (float)GAME_HEIGHT / height);
    return;
  }
  if (scene == (int)(HEIGHT / height) && scene_width == (int)width) return;
  scene = HEIGHT / height, scene_width = width;
  if (left) spilled = 1;
  if (open) apply();
}

void target_original(float *x, float *y) { *x = (float)GAME_WIDTH / across, *y = (float)GAME_HEIGHT / HEIGHT; }

// Also after the HOME menu, which had the screens for itself.
static void screens_give(void) {
  GX2DrcRenderMode mode = GX2GetSystemDRCMode();
  memset(tv, 0, tv_size), memset(drc, 0, drc_size);
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU, tv, tv_size);
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU, drc, drc_size);
  GX2SetTVBuffer(tv, tv_size, GX2_TV_RENDER_MODE_WIDE_720P, GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, GX2_BUFFERING_MODE_DOUBLE);
  GX2SetDRCBuffer(drc, drc_size, mode, GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, GX2_BUFFERING_MODE_DOUBLE);
  GX2SetTVScale(WIDTH, HEIGHT);
  GX2SetDRCScale(854, 480);
  GX2SetSwapInterval(1);
}

static int screens_open(void) {
  uint32_t unused;
  GX2DrcRenderMode mode = GX2GetSystemDRCMode();
  GX2CalcTVSize(GX2_TV_RENDER_MODE_WIDE_720P, GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, GX2_BUFFERING_MODE_DOUBLE, &tv_size, &unused);
  GX2CalcDRCSize(mode, GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, GX2_BUFFERING_MODE_DOUBLE, &drc_size, &unused);
  tv = memalign(GX2_SCAN_BUFFER_ALIGNMENT, tv_size), drc = memalign(GX2_SCAN_BUFFER_ALIGNMENT, drc_size);
  if (!tv || !drc) return 0;
  screens_give();
  return 1;
}

void target_shape(int wide) {
  across = wide ? WIDTH : 960, left = (WIDTH - across) / 2;
  reshaped = 1;
  if (open) apply();
}

int target_open(int wide) {
  target_shape(wide);
  if (!screens_open() || !draw_open()) return 0;
  color = (GX2ColorBuffer){.surface = {.dim = GX2_SURFACE_DIM_TEXTURE_2D, .width = WIDTH, .height = BUFFER_HEIGHT, .depth = 1, .mipLevels = 1,
                                       .format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, .use = GX2_SURFACE_USE_TEXTURE_COLOR_BUFFER_TV},
                           .viewNumSlices = 1};
  depth = (GX2DepthBuffer){.surface = {.dim = GX2_SURFACE_DIM_TEXTURE_2D, .width = WIDTH, .height = BUFFER_HEIGHT, .depth = 1, .mipLevels = 1,
                                       .format = GX2_SURFACE_FORMAT_FLOAT_R32, .use = GX2_SURFACE_USE_DEPTH_BUFFER | GX2_SURFACE_USE_TEXTURE},
                           .viewNumSlices = 1, .depthClear = 1};
  GX2CalcSurfaceSizeAndAlignment(&color.surface);
  GX2CalcSurfaceSizeAndAlignment(&depth.surface);
  uint32_t most = color.surface.imageSize > depth.surface.imageSize ? color.surface.imageSize : depth.surface.imageSize;
  fast_open(most, color.surface.alignment > depth.surface.alignment ? color.surface.alignment : depth.surface.alignment);
  if (!(color.surface.image = fast_take(0, color.surface.imageSize))) color.surface.image = memalign(color.surface.alignment, color.surface.imageSize);
  if (!(depth.surface.image = fast_take(1, depth.surface.imageSize))) depth.surface.image = memalign(depth.surface.alignment, depth.surface.imageSize);
  context = memalign(GX2_CONTEXT_STATE_ALIGNMENT, sizeof *context);
  if (!color.surface.image || !depth.surface.image || !context) return 0;
  screen = color, screen.surface.height = HEIGHT;
  GX2InitColorBufferRegs(&color);
  GX2InitColorBufferRegs(&screen);
  GX2InitDepthBufferRegs(&depth);
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU | GX2_INVALIDATE_MODE_COLOR_BUFFER, color.surface.image, color.surface.imageSize);
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU | GX2_INVALIDATE_MODE_DEPTH_BUFFER, depth.surface.image, depth.surface.imageSize);

  GX2SetupContextStateEx(context, TRUE);
  GX2SetContextState(context);
  GX2SetColorBuffer(&color, GX2_RENDER_TARGET_0);
  GX2SetDepthBuffer(&depth);
  GX2SetRasterizerClipControlHalfZ(TRUE, TRUE, TRUE);
  GX2SetCullOnlyControl(GX2_FRONT_FACE_CCW, FALSE, FALSE);
  // The Wii's buffer has no alpha in the mode the game sets. Ours is only for marks, and read as 1.
  masks();
  GX2ClearColor(&color, 0, 0, 0, 1);
  GX2ClearDepthStencilEx(&depth, 1, 0, GX2_CLEAR_FLAGS_DEPTH);
  open = 1;
  target_bind();
  return 1;
}

void target_close(void) {
  if (!open) return;
  open = 0, shown = 0, black_now = -1;
  if (!away) GX2DrawDone(), GX2SetTVEnable(FALSE), GX2SetDRCEnable(FALSE);
  draw_close();
  for (int i = 0; i < COPIES; i++) give(copies[i].to.surface.image), copies[i].to.surface.image = 0;
  free(found.to.surface.image), found.to.surface.image = 0;
  free(pad.surface.image), pad.surface.image = 0, marking = lined = 0;
  give(color.surface.image), give(depth.surface.image), free(context), free(tv), free(drc);
  color.surface.image = depth.surface.image = 0, free(aside), aside = 0;
}

void target_away(void) {
  if (open) GX2Invalidate(GX2_INVALIDATE_MODE_COLOR_BUFFER | GX2_INVALIDATE_MODE_DEPTH_BUFFER, 0, 0xFFFFFFFF), GX2DrawDone();  // So that target_keep finds it all.
  away = 1;
}

void target_back(void) {
  away = 0;
  if (!open) return;
  have_again();
  screens_give();
  if (hurry) GX2SetSwapInterval(0);
  shown = 0, black_now = -1;
  target_bind();
}

void target_slow(int on) {
  int wide = across == WIDTH, hurried = hurry;
  if (!open || on == slow) return;
  target_close(), slow = on;
  if (!target_open(wide)) log_line("panic: no memory for the picture");
  if (hurried) target_hurry();
  log_line("the picture is in the %s memory", slow ? "slow" : "fast");
}

void target_hurry(void) { hurry = 1, GX2SetSwapInterval(0); }

void target_capture(const char *path) { snprintf(capture, sizeof capture, "%s", path); }

static void write_little(uint8_t *to, uint32_t value) {
  for (int i = 0; i < 4; i++) to[i] = value >> 8 * i;
}

// Draws a part of a texture over a surface, from its first pixel on.
static void draw_over(GX2ColorBuffer *to, uint32_t width, uint32_t height, const GX2Texture *from, float s0, float t0, float s1, float t1, DrawState how) {
  static const float whole[4][4] = {{2, 0, 0, -1}, {0, -2, 0, 1}, {0, 0, 1, -1}, {0, 0, 0, 1}}, same[3][4] = {{1}, {0, 1}, {0, 0, 1}};
  const Vertex corners[4] = {{0, 0, 0, {255, 255, 255, 255}, s0, t0}, {1, 0, 0, {255, 255, 255, 255}, s1, t0},
                             {1, 1, 0, {255, 255, 255, 255}, s1, t1}, {0, 1, 0, {255, 255, 255, 255}, s0, t1}};
  GX2SetColorBuffer(to, GX2_RENDER_TARGET_0);
  GX2SetTargetChannelMasks(GX2_CHANNEL_MASK_RGBA, 0, 0, 0, 0, 0, 0, 0);
  GX2SetViewport(0, 0, width, height, 0, 1), GX2SetScissor(0, 0, width, height);
  DrawState was = draw_state;
  how.s_scale = how.t_scale = 1, how.alpha_above = -1;
  draw_state = how;
  memcpy(draw_state.projection, whole, sizeof whole), memcpy(draw_state.position, same, sizeof same);
  draw_quads(corners, 4, from, 0);
  draw_state = was;
  GX2Invalidate(GX2_INVALIDATE_MODE_COLOR_BUFFER | GX2_INVALIDATE_MODE_TEXTURE, to->surface.image, to->surface.imageSize);
  GX2SetColorBuffer(&color, GX2_RENDER_TARGET_0);
  masks();
  apply();
}

static GX2Texture texture_of(const GX2Surface *surface, uint32_t alpha) {
  GX2Texture texture = {.surface = *surface, .viewNumMips = 1, .viewNumSlices = 1, .compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, alpha)};
  GX2InitTextureRegs(&texture);
  return texture;
}

static void copy_from(GX2ColorBuffer *to, const GX2Surface *from, Part part) {
  GX2Texture picture = texture_of(from, GX2_SQ_SEL_1);
  float width = from->width, height = from->height;
  GX2Invalidate(GX2_INVALIDATE_MODE_COLOR_BUFFER | GX2_INVALIDATE_MODE_TEXTURE, from->image, from->imageSize);
  draw_over(to, part.width, part.height, &picture, part.x / width, part.y / height, (part.x + part.width) / width, (part.y + part.height) / height,
            (DrawState){0});
}
static void copy_part(GX2ColorBuffer *to, Part part) { copy_from(to, &color.surface, part); }

// A surface to copy to. Without an image if there is no memory for it.
static GX2ColorBuffer surface_for(uint32_t width, uint32_t height, GX2TileMode mode, int part, GX2SurfaceUse use) {
  GX2ColorBuffer to = {.surface = {.dim = GX2_SURFACE_DIM_TEXTURE_2D, .width = width, .height = height, .depth = 1, .mipLevels = 1,
                                   .format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, .use = use,
                                   .tileMode = mode},
                       .viewNumSlices = 1};
  GX2CalcSurfaceSizeAndAlignment(&to.surface);
  GX2InitColorBufferRegs(&to);
  if (part) to.surface.image = fast_take(part, to.surface.imageSize);
  if (!to.surface.image) to.surface.image = memalign(to.surface.alignment, to.surface.imageSize);
  if (to.surface.image) GX2Invalidate(GX2_INVALIDATE_MODE_CPU, to.surface.image, to.surface.imageSize);
  return to;
}

static void clear_part(Part part) {
  GX2SetScissor(part.x, part.y, part.width, part.height);
  GX2SetViewport(0, 0, WIDTH, BUFFER_HEIGHT, 0, 1);
  draw_clear();
  apply();
}

const GX2Texture *target_copy(uint32_t x, uint32_t y, uint32_t width, uint32_t height, const void *name, int clear) {
  static uint32_t made;
  Part part = part_of(x, y, width, height);
  if (!open || !part.width || !part.height) return 0;

  typeof(&copies[0]) copy = 0;
  for (int i = 0; i < COPIES && !copy; i++) if (copies[i].to.surface.image && copies[i].name == name) copy = &copies[i];
  for (int i = 0; i < COPIES && !copy; i++) if (!copies[i].to.surface.image) copy = &copies[i];
  if (!copy) {
    copy = &copies[0];
    for (int i = 1; i < COPIES; i++) if (copies[i].made < copy->made) copy = &copies[i];
  }
  if (copy->to.surface.image && (copy->to.surface.width != part.width || copy->to.surface.height != part.height)) {
    GX2DrawDone();  // It may still be drawn with.
    give(copy->to.surface.image), copy->to.surface.image = 0;
  }
  if (!copy->to.surface.image) {
    copy->to = surface_for(part.width, part.height, GX2_TILE_MODE_DEFAULT, copy - copies + 2, GX2_SURFACE_USE_TEXTURE | GX2_SURFACE_USE_COLOR_BUFFER);
    if (!copy->to.surface.image) return 0;
    copy->texture = (GX2Texture){.surface = copy->to.surface, .viewNumMips = 1, .viewNumSlices = 1,
                                 .compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A)};
    GX2InitTextureRegs(&copy->texture);
  }
  copy->name = name, copy->made = ++made, copy->dot = scene;
  Place p = place();
  copy->scale = scene ? width * p.sx / part.width : 1, copy->shift = scene ? (p.from + x * p.sx - part.x) / part.width : 0;
  copy_part(&copy->to, part);
  if (clear) clear_part(part);
  return &copy->texture;
}

void target_copy_across(const GX2Texture *texture, float *scale, float *shift) {
  *scale = 1, *shift = 0;
  for (int i = 0; scene && i < COPIES; i++) if (&copies[i].texture == texture) *scale = copies[i].scale, *shift = copies[i].shift;
}

int target_copy_dots(const GX2Texture *texture, float *dot, float *from) {
  for (int i = 0; i < COPIES; i++) {
    if (&copies[i].texture != texture) continue;
    *dot = copies[i].dot, *from = copies[i].shift * copies[i].to.surface.width;
    return 1;
  }
  return 0;
}

const GX2Texture *target_found(const GX2Texture *copy, int filter) {
  static uint32_t made;
  static int with;
  uint32_t width = draw_state.cells_across, height = draw_state.cells_down;
  if (found.to.surface.image && (found.to.surface.width != width || found.to.surface.height != height)) {
    GX2DrawDone();  // It may still be drawn with.
    free(found.to.surface.image), found.to.surface.image = 0;
  }
  int is_new = !found.to.surface.image;
  if (is_new) {
    found.to = surface_for(width, height, GX2_TILE_MODE_DEFAULT, 0, GX2_SURFACE_USE_TEXTURE | GX2_SURFACE_USE_COLOR_BUFFER);
    if (!found.to.surface.image) return 0;
    found.texture = (GX2Texture){.surface = found.to.surface, .viewNumMips = 1, .viewNumSlices = 1,
                                 .compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A)};
    GX2InitTextureRegs(&found.texture);
  }
  for (int i = 0; i < COPIES; i++) {
    if (&copies[i].texture != copy) continue;
    if (!is_new && made == copies[i].made && with == filter) break;
    made = copies[i].made, with = filter;
    DrawState how = {.filter = filter, .dot = draw_state.dot, .dots_from = draw_state.dots_from, .width = draw_state.width, .height = draw_state.height,
                     .cells_across = width, .cells_down = height};
    draw_over(&found.to, width, height, copy, 0, 0, 1, 1, how);
  }
  return &found.texture;
}

static void write_picture(const char *path, const GX2Surface *from, uint32_t width, uint32_t height) {
  // Drawn over to a surface with its rows in order. GX2CopySurface would do, but Cemu keeps what that makes to itself.
  GX2ColorBuffer copy = surface_for(width, height, GX2_TILE_MODE_LINEAR_ALIGNED, 0, GX2_SURFACE_USE_TEXTURE | GX2_SURFACE_USE_COLOR_BUFFER);
  GX2Surface plain = copy.surface;
  uint32_t bytes = (width * 3 + 3) & ~3u;
  uint8_t *row = calloc(bytes, 1), header[54] = {'B', 'M'};
  FILE *file = plain.image && row ? fopen(path, "wb") : 0;
  if (file) {
    copy_from(&copy, from, (Part){0, 0, width, height});
    GX2DrawDone();
    DCInvalidateRange(plain.image, plain.imageSize);
    write_little(header + 2, 54 + bytes * height), header[10] = 54, header[14] = 40, header[26] = 1, header[28] = 24;
    write_little(header + 18, width), write_little(header + 22, height);
    fwrite(header, 1, sizeof header, file);
    for (int y = height - 1; y >= 0; y--) {
      const uint8_t *dots = (const uint8_t *)plain.image + y * plain.pitch * 4;
      for (uint32_t x = 0; x < width; x++) row[x * 3] = dots[x * 4 + 2], row[x * 3 + 1] = dots[x * 4 + 1], row[x * 3 + 2] = dots[x * 4];
      fwrite(row, 1, bytes, file);
    }
    fclose(file);
  }
  log_line(file ? "picture %s" : "no picture %s", path);
  free(row), free(plain.image);
}

// What a scene left on them, before the picture is shown.
static void blacken_bars(void) {
  uint8_t was[4];
  memcpy(was, draw_state.clear_color, 4), memcpy(draw_state.clear_color, (uint8_t[]){0, 0, 0, 255}, 4);
  clear_part((Part){0, 0, left, BUFFER_HEIGHT}), clear_part((Part){left + across, 0, left, BUFFER_HEIGHT});
  memcpy(draw_state.clear_color, was, 4);
}

int target_marking(void) { return marking; }

int target_lined(float dot) {
  if (dot != HEIGHT / (PAD_HEIGHT / 2)) return 0;
  if (!pad.surface.image) pad = surface_for(PAD_WIDTH, PAD_HEIGHT, GX2_TILE_MODE_DEFAULT, 0, GX2_SURFACE_USE_TEXTURE_COLOR_BUFFER_TV);
  if (!pad.surface.image) return 0;
  lined = 1;
  if (!marking) marking = 1, masks();
  return 1;
}

static void draw_pad(void) {
  GX2Texture picture = texture_of(&color.surface, GX2_SQ_SEL_A);
  draw_over(&pad, PAD_WIDTH, PAD_HEIGHT, &picture, 0, 0, 1, (float)HEIGHT / BUFFER_HEIGHT, (DrawState){.filter = FILTER_PAD, .width = WIDTH, .height = BUFFER_HEIGHT});
}

void target_present(int clear) {
  if (spilled && left) blacken_bars();
  spilled = scene && left;
  GX2Invalidate(GX2_INVALIDATE_MODE_COLOR_BUFFER | GX2_INVALIDATE_MODE_TEXTURE, color.surface.image, color.surface.imageSize);
  if (lined) draw_pad();
  if (capture[0]) {
    write_picture(capture, &color.surface, WIDTH, HEIGHT);
    char *end = strrchr(capture, '.');
    if (lined && end) snprintf(end, sizeof capture - (end - capture), "-gamepad.bmp"), write_picture(capture, &pad.surface, PAD_WIDTH, PAD_HEIGHT);
    capture[0] = 0;
  }
  GX2CopyColorBufferToScanBuffer(&screen, GX2_SCAN_TARGET_TV);
  GX2CopyColorBufferToScanBuffer(lined ? &pad : &screen, GX2_SCAN_TARGET_DRC);
  marking = lined, lined = 0, masks();
  shown = 1;
  target_bind();
  if (reshaped) clear_part((Part){0, 0, WIDTH, BUFFER_HEIGHT}), reshaped = 0;  // The bars at the sides, too.
  else if (clear) clear_part((Part){left, 0, across, BUFFER_HEIGHT});
  OSTick start = OSGetSystemTick();
  GX2DrawDone();  // The memory for vertices and the textures that go away are then free to change.
  target_work.drawing += OSGetSystemTick() - start;
  draw_new_frame();
}

void target_swap(int black) {
  static uint32_t swaps;
  if (shown && (!hurry || ++swaps % 16 == 0)) GX2SwapScanBuffers();
  GX2Flush();
  if (black != black_now && (shown || black)) GX2SetTVEnable(!black), GX2SetDRCEnable(!black), black_now = black;
  shown = 0;
  OSTick start = OSGetSystemTick();
  if (!hurry) GX2WaitForVsync();
  target_work.screens += OSGetSystemTick() - start;
}
