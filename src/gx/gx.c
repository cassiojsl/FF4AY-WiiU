// The Wii's graphics library, as far as the game uses it: one texture or none, times the color of the vertices. Anything else is
// noted in the log by vertices_report.
#include <math.h>
#include <coreinit/time.h>
#include <stdint.h>
#include <string.h>

#include "draw.h"
#include "gx.h"
#include "log.h"
#include "mods/choices.h"
#include "os/home.h"
#include "os/settings.h"
#include "target.h"
#include "texture_decode.h"
#include "textures.h"
#include "vertices.h"

enum { MATRICES = 21 };  // Each takes three of the Wii's rows, so their names go by three.
static float positions[MATRICES][3][4];
static uint32_t matrix;
static int textured, in_pixels;
static int in_scene, deep;  // What is drawn is still to be enlarged; some of it was in perspective.

// Draws what waits, with things as they are. Whatever changes them calls this first.
GxWork gx_work;

// A scene is changed as it is enlarged, so nothing drawn over it is. One in perspective has more than the game's dots, and keeps them.
static void choose_filter(const GX2Texture *texture) {
  static const uint8_t kinds[] = {[FILTER_SHARP] = FILTER_PLAIN, [FILTER_BILINEAR] = FILTER_PLAIN, [FILTER_SOFT] = FILTER_DOTS_SOFT,
                                  [FILTER_SCANLINES] = FILTER_LINES, [FILTER_TELEVISION] = FILTER_CRT};
  int saturation = choice(SATURATION);
  if (!target_copy_dots(texture, &draw_state.dot, &draw_state.dots_from)) return;
  draw_state.filter = draw_state.dot && !deep ? kinds[choice(FILTER)] : FILTER_PLAIN;
  if (draw_state.filter == FILTER_PLAIN && saturation == 100) draw_state.filter = FILTER_NONE;
  draw_state.width = texture->surface.width, draw_state.height = texture->surface.height, draw_state.saturation = saturation / 100.0f;
  if ((draw_state.filter == FILTER_LINES || draw_state.filter == FILTER_CRT) && target_lined(draw_state.dot)) draw_state.mark = MARK_SCENE;
  if (draw_state.filter != FILTER_CRT) return;
  draw_state.cells_across = floorf((draw_state.width - draw_state.dots_from) / draw_state.dot - 0.01f) + 1;  // The last can be cut by the screen's side.
  draw_state.cells_down = floorf(draw_state.height / draw_state.dot - 0.01f) + 1;
  draw_state.found = target_found(texture, FILTER_GLOW);
  if (!draw_state.found) draw_state.filter = FILTER_PLAIN, draw_state.mark = MARK_NONE;
}

static void flush(void) {
  uint32_t count;
  const Vertex *vertices = vertices_take(&count);
  if (!count) return;
  const GX2Texture *texture = 0;
  const GX2Sampler *sampler = 0;
  draw_state.s_scale = draw_state.t_scale = 1, draw_state.s_shift = 0, draw_state.filter = FILTER_NONE, draw_state.found = 0;
  draw_state.mark = target_marking() && !in_scene ? MARK_OVER : MARK_NONE;  // A scene is copied away first.
  if (in_scene && draw_state.projection[3][2] != 0) deep = 1;
  if (textured) {
    float width, height;
    if (!(texture = textures_current(draw_state.projection[3][2] != 0, &sampler, &width, &height))) return;
    if (in_pixels) draw_state.s_scale = 1 / width, draw_state.t_scale = 1 / height;
    float scale, shift;
    target_copy_across(texture, &scale, &shift);
    draw_state.s_scale *= scale, draw_state.s_shift = shift;
    if (!in_scene) choose_filter(texture);
  }
  memcpy(draw_state.position, positions[matrix], sizeof draw_state.position);
  draw_quads(vertices, count, texture, sampler);
  gx_work.draws++, gx_work.vertices += count;
}

void gx_flush(void) {
  video_draw_point();  // Everything that draws, or changes how, comes by here.
  OSTick start = OSGetSystemTick();
  flush();
  gx_work.ticks += OSGetSystemTick() - start;
}

static void only(const char *function, uint32_t value, uint32_t known) {
  if (value != known) vertices_report(function, value);
}

void *g_GXInit(void *fifo, uint32_t size) {
  (void)size;
  video_draw_point();
  if (!target_open(settings_wide())) log_line("panic: no memory for the picture");
  return fifo;
}

void g_GXSetVtxDesc(uint32_t attribute, uint32_t type) { gx_flush(), vertices_describe(attribute, type); }
void g_GXClearVtxDesc(void) { gx_flush(), vertices_clear_description(); }
void g_GXSetVtxAttrFmt(uint32_t format, uint32_t attribute, uint32_t count, uint32_t type, uint32_t shift) {
  gx_flush(), vertices_format(format, attribute, count, type, shift);
}
void g_GXBegin(uint32_t shape, uint32_t format, uint32_t count) {
  only("GXBegin", shape, 0x80);  // Quads
  gx_flush(), vertices_begin(format, count);
}
void g_GXInvalidateVtxCache(void) {}

void g_GXLoadTexObj(const uint32_t *object, uint32_t map) { only("GXLoadTexObj", map, 0), gx_flush(), textures_load(object); }
void g_GXLoadTlut(const uint32_t *object, uint32_t name) { gx_flush(), textures_load_palette(object, name); }
void g_GXInvalidateTexAll(void) {}
void g_GXSetNumTexGens(uint32_t count) { if (count > 1) vertices_report("GXSetNumTexGens", count); }
void g_GXSetTexCoordScaleManually(uint32_t coordinate, uint32_t on, uint32_t s, uint32_t t) {
  if (coordinate || (on && (s != 1 || t != 1))) vertices_report("GXSetTexCoordScaleManually", s << 16 | t);
  gx_flush(), in_pixels = on & 1;
}

void g_GXSetNumChans(uint32_t count) { only("GXSetNumChans", count, 1); }
void g_GXSetChanCtrl(uint32_t channel, uint32_t lit, uint32_t ambient, uint32_t material) {
  (void)ambient;
  if (channel == 4 && (lit || material != 1)) vertices_report("GXSetChanCtrl", lit << 8 | material);  // Colors come from the vertices.
}
void g_GXSetNumTevStages(uint32_t count) { only("GXSetNumTevStages", count, 1); }
void g_GXSetTevOrder(uint32_t stage, uint32_t coordinate, uint32_t map, uint32_t channel) { (void)coordinate, (void)map, (void)channel, only("GXSetTevOrder", stage, 0); }
void g_GXSetTevOp(uint32_t stage, uint32_t mode) {
  if (stage || (mode != 0 && mode != 4)) vertices_report("GXSetTevOp", stage << 8 | mode);
  gx_flush(), textured = mode == 0;
}

void g_GXSetAlphaCompare(uint32_t compare, uint8_t reference, uint32_t join, uint32_t other) {
  if ((compare != 4 && compare != 7) || join || other != 7) vertices_report("GXSetAlphaCompare", compare << 16 | join << 8 | other);
  gx_flush(), draw_state.alpha_above = compare == 4 ? reference : -1;
}
void g_GXSetBlendMode(uint32_t type, uint32_t from, uint32_t to) {
  if (type > 1 || (type && (from != 4 || to != 5))) vertices_report("GXSetBlendMode", type << 16 | from << 8 | to);
  gx_flush(), draw_state.blend = type == 1;
}
void g_GXSetZMode(uint8_t test, uint32_t compare, uint8_t write) {
  gx_flush(), draw_state.depth_test = test, draw_state.depth_compare = compare, draw_state.depth_write = write;
}
void g_GXSetZCompLoc(uint8_t before) { (void)before; }  // Only whether what the alpha test drops still counts for depth.
void g_GXSetColorUpdate(uint8_t on) { only("GXSetColorUpdate", on, 1); }
void g_GXSetCullMode(uint32_t mode) { only("GXSetCullMode", mode, 0); }

void g_GXSetFog(uint32_t type, float start, float end, float near, float far, const uint8_t *color) {
  (void)near, (void)far;
  if (type && type != 2) vertices_report("GXSetFog", type);  // Linear, in a perspective.
  gx_flush();
  draw_state.fog = type != 0, draw_state.fog_start = start, draw_state.fog_end = end;
  memcpy(draw_state.fog_color, color, 4);
}

void g_GXSetProjection(const float from[4][4], uint32_t flat) {
  gx_flush();
  float (*to)[4] = draw_state.projection;
  memset(to, 0, sizeof draw_state.projection);
  to[0][0] = from[0][0], to[1][1] = from[1][1], to[2][2] = from[2][2], to[2][3] = from[2][3];
  if (flat) to[0][3] = from[0][3], to[1][3] = from[1][3], to[3][3] = 1;
  else to[0][2] = from[0][2], to[1][2] = from[1][2], to[3][2] = -1;
}
void g_GXLoadPosMtxImm(const float from[3][4], uint32_t name) {
  if (name % 3 || name / 3 >= MATRICES) {
    vertices_report("GXLoadPosMtxImm", name);
    return;
  }
  gx_flush(), memcpy(positions[name / 3], from, sizeof positions[0]);
}
void gx_move(float x, float y) {
  gx_flush();
  for (int row = 0; row < 3; row++) positions[matrix][row][3] += positions[matrix][row][0] * x + positions[matrix][row][1] * y;
}
void g_GXSetCurrentMtx(uint32_t name) {
  if (name % 3 || name / 3 >= MATRICES) vertices_report("GXSetCurrentMtx", name);
  else gx_flush(), matrix = name / 3;
}

// The game makes its scenes in 432 x 240 of the picture, copies that (fn_800159B8) and stretches it over the screen. As long as it
// does, this is where to: its size is at 0x38. Drawn as large as the screen to begin with, nothing is lost.
extern const uint32_t *g_lbl_802A9680;
void g_GXSetViewport(float x, float y, float width, float height, float near, float far) {
  gx_flush();
  const uint32_t *to = g_lbl_802A9680;
  int zoom = to && to[14] && to[15] && to[14] <= 640 && to[15] <= 456;
  if (zoom && !in_scene) deep = 0;
  in_scene = zoom;
  float across = 1, down = 1;
  if (zoom && settings_soft()) target_original(&across, &down);  // The game's own filter then stretches it, as on the Wii.
  if (zoom && !settings_soft()) target_scene(to[14], to[15]);
  else target_zoom(across, down);
  target_viewport(x, y, width, height, near, far);
}
void g_GXSetViewportJitter(float x, float y, float width, float height, float near, float far, uint32_t field) {  // For interlaced pictures. Ours is not.
  (void)field, g_GXSetViewport(x, y, width, height, near, far);
}
void g_GXSetScissor(uint32_t x, uint32_t y, uint32_t width, uint32_t height) { gx_flush(), target_scissor(x, y, width, height); }

void g_GXSetCopyClear(const uint8_t *color, uint32_t depth) { (void)depth, memcpy(draw_state.clear_color, color, 4); }  // Always the farthest.
int g_fn_80019794(void);  // How wide the screen is for the menus.
static struct { const GX2Texture *texture; Vertex corners[4]; } pictures[8];
static int picture_count;
void gx_picture(const GX2Texture *texture, float x, float y, float width, float height, float s0, float t0, float s1, float t1) {
  if (picture_count == sizeof pictures / sizeof *pictures) return;
  pictures[picture_count].texture = texture;
  for (int i = 0; i < 4; i++) {
    int right = i == 1 || i == 2, low = i >= 2;
    pictures[picture_count].corners[i] = (Vertex){x + (right ? width : 0), y + (low ? height : 0), 0, {255, 255, 255, 255}, right ? s1 : s0, low ? t1 : t0};
  }
  picture_count++;
}

static void draw_pictures(void) {
  static GX2Sampler sampler;
  static int made;
  if (!picture_count) return;
  if (!made) GX2InitSampler(&sampler, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_POINT), made = 1;
  DrawState before = draw_state;
  draw_state.s_scale = draw_state.t_scale = 1, draw_state.s_shift = 0, draw_state.filter = FILTER_NONE;
  draw_state.mark = target_marking() ? MARK_OVER : MARK_NONE;
  draw_state.blend = 1, draw_state.depth_test = draw_state.fog = 0, draw_state.alpha_above = -1;
  // As the game's menus: 480 lines, and as wide as it says the screen is. What it drew last may have been a scene, with places of its own.
  const float projection[4][4] = {{2.0f / g_fn_80019794(), 0, 0, -1}, {0, 2.0f / 480, 0, 1}, {0, 0, 0, -0.5f}, {0, 0, 0, 1}}, position[3][4] = {{1}, {0, -1}, {0, 0, 1}};
  memcpy(draw_state.projection, projection, sizeof projection), memcpy(draw_state.position, position, sizeof position);
  target_zoom(1, 1), target_viewport(0, 0, 640, 456, 0, 1), target_scissor(0, 0, 640, 456);
  for (int i = 0; i < picture_count; i++) draw_quads(pictures[i].corners, 4, pictures[i].texture, &sampler);
  draw_state = before, picture_count = 0;
}

void g_GXCopyDisp(void *to, uint8_t clear) {
  (void)to;
  gx_flush(), draw_pictures(), target_present(clear);
  textures_new_frame();
}

static struct { uint32_t x, y, width, height, bytes; } copy;
void g_GXSetTexCopySrc(uint16_t x, uint16_t y, uint16_t width, uint16_t height) { copy.x = x, copy.y = y, copy.width = width, copy.height = height; }
void g_GXSetTexCopyDst(uint16_t width, uint16_t height, uint32_t format, uint8_t halved) {  // Stretching it is up to who draws with it.
  if (halved) vertices_report("GXSetTexCopyDst", format);
  copy.bytes = texture_bytes(format & 15, width, height);
}
void g_GXCopyTex(void *to, uint8_t clear) {
  gx_flush();
  const GX2Texture *texture = target_copy(copy.x, copy.y, copy.width, copy.height, to, clear);
  if (texture) textures_copied(to, copy.bytes, texture);
  else vertices_report("GXCopyTex", copy.width << 16 | copy.height);
}

void g_GXDrawDone(void) { gx_flush(); }  // What was drawn uses copies of ours, so the game may change its own at once.

// How the Wii sends its picture to the TV. Ours goes there as it is.
void g_GXSetDispCopySrc(void) {}
void g_GXSetDispCopyDst(void) {}
uint32_t g_GXSetDispCopyYScale(void) { return 456; }
void g_GXSetDispCopyGamma(void) {}
void g_GXSetCopyFilter(void) {}
void g_GXSetPixelFmt(void) {}
void g_GXSetDither(void) {}
void g_GXSetFieldMode(void) {}
