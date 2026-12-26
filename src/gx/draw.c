#include "draw.h"

#include <gx2/draw.h>
#include <gx2/enum.h>
#include <gx2/mem.h>
#include <gx2/registers.h>
#include <gx2/shaders.h>
#include <gx2/utils.h>
#include <gx2r/mem.h>
#include <malloc.h>
#include <string.h>
#include <whb/gfx.h>

#include "log.h"
#include "shaders/filter.h"
#include "shaders/im3d.h"

enum { MOST_VERTICES = 0x30000 };  // For one frame: 5 MB.
enum { PROJECTION = 0, VIEW = 16, WORLD = 32, FOG = 48, FOG_COLOR = 0 };  // Where the shaders have their values.
typedef struct { float x, y, z; uint8_t color[4]; float s, t; } Ready;

DrawState draw_state = {.s_scale = 1, .t_scale = 1, .alpha_above = -1, .depth_compare = 3};

static WHBGfxShaderGroup shaders;
static struct { WHBGfxShaderGroup group; uint32_t projection, position, picture, strength, cells; } filters[FILTERS];
static Ready *ready;
static uint32_t used, draws;
static GX2Texture white;
static GX2Sampler plain, blended;

static uint32_t place_of(const GX2UniformVar *uniforms, uint32_t count, const char *name) {
  for (uint32_t i = 0; i < count; i++) if (!strcmp(uniforms[i].name, name)) return uniforms[i].offset;
  return ~0u;
}

static int load(WHBGfxShaderGroup *group, const unsigned char *file) {
  if (!WHBGfxLoadGFDShaderGroup(group, 0, file)) return 0;
  WHBGfxInitShaderAttribute(group, "in_pos", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32);
  WHBGfxInitShaderAttribute(group, "in_color", 0, 12, GX2_ATTRIB_FORMAT_UNORM_8_8_8_8);
  WHBGfxInitShaderAttribute(group, "in_tex0", 0, 16, GX2_ATTRIB_FORMAT_FLOAT_32_32);
  return WHBGfxInitFetchShader(group);
}

static int load_filters(void) {
  static const unsigned char *const files[FILTERS] = {0, plain_gsh, soft_gsh, lines_gsh, crt_gsh, glow_gsh, pad_gsh};
  for (int i = 1; i < FILTERS; i++) {
    if (!load(&filters[i].group, files[i])) return 0;
    const GX2VertexShader *vertex = filters[i].group.vertexShader;
    const GX2PixelShader *pixel = filters[i].group.pixelShader;
    filters[i].projection = place_of(vertex->uniformVars, vertex->uniformVarCount, "projection");
    filters[i].position = place_of(vertex->uniformVars, vertex->uniformVarCount, "position");
    filters[i].picture = place_of(pixel->uniformVars, pixel->uniformVarCount, "picture");
    filters[i].strength = place_of(pixel->uniformVars, pixel->uniformVarCount, "strength");
    filters[i].cells = place_of(pixel->uniformVars, pixel->uniformVarCount, "cells");
  }
  return 1;
}

static void *take(GX2RResourceFlags flags, uint32_t size, uint32_t alignment) { (void)flags; return memalign(alignment, size); }
static void give(GX2RResourceFlags flags, void *memory) { (void)flags; free(memory); }

int draw_open(void) {
  GX2RSetAllocator(take, give);
  if (!load(&shaders, im3d_gsh) || !load_filters()) return 0;

  white.surface = (GX2Surface){.dim = GX2_SURFACE_DIM_TEXTURE_2D, .width = 1, .height = 1, .depth = 1, .mipLevels = 1,
                               .format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, .use = GX2_SURFACE_USE_TEXTURE, .tileMode = GX2_TILE_MODE_LINEAR_ALIGNED};
  white.viewNumMips = white.viewNumSlices = 1;
  white.compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A);
  GX2CalcSurfaceSizeAndAlignment(&white.surface);
  GX2InitTextureRegs(&white);
  white.surface.image = memalign(white.surface.alignment, white.surface.imageSize);
  ready = memalign(GX2_VERTEX_BUFFER_ALIGNMENT, MOST_VERTICES * sizeof *ready);
  if (!white.surface.image || !ready) return 0;
  memset(white.surface.image, 0xFF, white.surface.imageSize);
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE, white.surface.image, white.surface.imageSize);
  GX2InitSampler(&blended, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_LINEAR);
  GX2InitSampler(&plain, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_POINT);
  return 1;
}

void draw_close(void) {
  WHBGfxFreeShaderGroup(&shaders);
  for (int i = 1; i < FILTERS; i++) WHBGfxFreeShaderGroup(&filters[i].group);
  free(white.surface.image), free(ready);
  white.surface.image = 0, ready = 0;
}

uint32_t draw_new_frame(void) {
  uint32_t were = draws;
  used = draws = 0;
  return were;
}

static void draw(const Vertex *vertices, uint32_t count, const GX2Texture *texture, const GX2Sampler *sampler, const float columns[3][16],
                 const float fog[4], const float fog_color[4], float s_scale, float s_shift, float t_scale, int filter) {
  if (used + count > MOST_VERTICES) {
    vertices_report("too many vertices", 0);
    return;
  }
  Ready *to = ready + used;
  for (uint32_t i = 0; i < count; i++) {
    const Vertex *v = &vertices[i];
    to[i].x = v->x, to[i].y = v->y, to[i].z = v->z, to[i].s = v->s * s_scale + s_shift, to[i].t = 1 - v->t * t_scale;
    memcpy(to[i].color, v->color, 4);
  }
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, to, count * sizeof *to);
  GX2SetShaderMode(GX2_SHADER_MODE_UNIFORM_REGISTER);
  WHBGfxShaderGroup *group = filter ? &filters[filter].group : &shaders;
  GX2SetFetchShader(&group->fetchShader);
  GX2SetVertexShader(group->vertexShader);
  GX2SetPixelShader(group->pixelShader);
  if (filter) {
    const DrawState *s = &draw_state;
    const float picture[4] = {s->width, s->height, s->dot, s->dots_from}, strength[4] = {s->saturation};
    const float cells[4] = {s->cells_across, s->cells_down};
    GX2SetVertexUniformReg(filters[filter].projection, 16, columns[0]);
    GX2SetVertexUniformReg(filters[filter].position, 16, columns[2]);
    if (filters[filter].picture != ~0u) GX2SetPixelUniformReg(filters[filter].picture, 4, picture);
    if (filters[filter].strength != ~0u) GX2SetPixelUniformReg(filters[filter].strength, 4, strength);
    if (filters[filter].cells != ~0u) GX2SetPixelUniformReg(filters[filter].cells, 4, cells);
    if (s->found) GX2SetPixelTexture(s->found, 1), GX2SetPixelSampler(&blended, 1);
  } else {
    GX2SetVertexUniformReg(PROJECTION, 16, columns[0]);
    GX2SetVertexUniformReg(VIEW, 16, columns[1]);
    GX2SetVertexUniformReg(WORLD, 16, columns[2]);
    GX2SetVertexUniformReg(FOG, 4, fog);
    GX2SetPixelUniformReg(FOG_COLOR, 4, fog_color);
  }
  GX2SetPixelTexture(texture ? texture : &white, 0);
  GX2SetPixelSampler(sampler ? sampler : filter == FILTER_PAD ? &blended : &plain, 0);
  GX2SetAttribBuffer(0, count * sizeof *to, sizeof *to, to);
  GX2DrawEx(GX2_PRIMITIVE_MODE_QUADS, count, 0, 1);
  used += (count + 15) & ~15u;  // Buffers start at a multiple of 64 bytes.
  draws++;
}

static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, no_fog[4] = {0, 0, 0, 1};

static void set_blend(int on, int mark) {
  GX2SetColorControl(GX2_LOGIC_OP_COPY, on || mark == MARK_OVER ? 1 : 0, FALSE, TRUE);
  GX2SetBlendControl(GX2_RENDER_TARGET_0, on ? GX2_BLEND_MODE_SRC_ALPHA : GX2_BLEND_MODE_ONE, on ? GX2_BLEND_MODE_INV_SRC_ALPHA : GX2_BLEND_MODE_ZERO,
                     GX2_BLEND_COMBINE_MODE_ADD, mark != MARK_NONE, mark == MARK_OVER ? GX2_BLEND_MODE_ZERO : GX2_BLEND_MODE_ONE,
                     on && mark != MARK_NONE ? GX2_BLEND_MODE_INV_SRC_ALPHA : GX2_BLEND_MODE_ZERO, GX2_BLEND_COMBINE_MODE_ADD);
}

void draw_quads(const Vertex *vertices, uint32_t count, const GX2Texture *texture, const GX2Sampler *sampler) {
  const DrawState *s = &draw_state;
  float columns[3][16], fog[4] = {0, 0, 0, 1}, fog_color[4];
  count &= ~3u;
  if (!count) return;
  memcpy(columns[1], identity, sizeof identity);
  for (int column = 0; column < 4; column++) {
    for (int row = 0; row < 4; row++) {
      columns[0][column * 4 + row] = s->projection[row][column] + (row == 2 ? s->projection[3][column] : 0);  // Depth from 0 to w.
      columns[2][column * 4 + row] = row < 3 ? s->position[row][column] : column == 3;
    }
    fog_color[column] = s->fog_color[column] / 255.0f;
  }
  if (s->fog && s->fog_end != s->fog_start) fog[1] = s->fog_end, fog[2] = 1 / (s->fog_start - s->fog_end), fog[3] = 0;
  set_blend(s->blend, s->mark);
  GX2SetDepthOnlyControl(s->depth_test, s->depth_test && s->depth_write, s->depth_compare);  // The order of comparisons is the same.
  GX2SetAlphaTest(s->alpha_above >= 0, GX2_COMPARE_FUNC_GREATER, (s->alpha_above + 0.5f) / 255);
  draw(vertices, count, texture, sampler, columns, fog, fog_color, s->s_scale, s->s_shift, s->t_scale, texture ? s->filter : FILTER_NONE);
}

// Leaves the viewport as it is: a square around everything, whatever it shows.
void draw_clear(void) {
  float columns[3][16];
  Vertex corners[4] = {{.x = -1, .y = -1}, {.x = 1, .y = -1}, {.x = 1, .y = 1}, {.x = -1, .y = 1}};
  for (int i = 0; i < 4; i++) memcpy(corners[i].color, draw_state.clear_color, 3), corners[i].z = 1;  // No scene there: see MARK_SCENE.
  for (int i = 0; i < 3; i++) memcpy(columns[i], identity, sizeof identity);
  set_blend(0, MARK_NONE);
  GX2SetDepthOnlyControl(TRUE, TRUE, GX2_COMPARE_FUNC_ALWAYS);
  GX2SetAlphaTest(FALSE, GX2_COMPARE_FUNC_ALWAYS, 0);
  draw(corners, 4, 0, 0, columns, no_fog, no_fog, 1, 0, 1, FILTER_NONE);
}
