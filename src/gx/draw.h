// Draws as the game has set things up.
#pragma once
#include <gx2/sampler.h>
#include <gx2/texture.h>

#include "vertices.h"

enum { FILTER_NONE, FILTER_PLAIN, FILTER_DOTS_SOFT, FILTER_LINES, FILTER_CRT, FILTER_GLOW, FILTER_PAD, FILTERS };  // The last two are target.c's.
enum { MARK_NONE, MARK_SCENE, MARK_OVER };  // What is drawn leaves in the picture's alpha: nothing of use, 1 where it is a scene, less where it covers one.
typedef struct {
  float projection[4][4], position[3][4];  // As the Wii has them: rows first, depth from -w to 0.
  float s_scale, t_scale;                  // From the game's texture coordinates to 0 to 1.
  float s_shift;                           // Added after that.
  int blend, depth_test, depth_compare, depth_write;
  int alpha_above;  // Only pixels with more alpha than this, or -1 for all.
  int fog;
  float fog_start, fog_end;
  uint8_t fog_color[4], clear_color[4];
  int filter;  // How the texture is changed: one of these. The next are for all but the first.
  float dot, dots_from, width, height;  // Pixels of the texture for each dot of the game, where the first begins, and how large it is.
  int mark;  // One of those.
  float saturation;  // 1 leaves the colors alone.
  const GX2Texture *found;  // For FILTER_CRT: what target_found gave.
  float cells_across, cells_down;  // How many dots of the game the texture has.
} DrawState;
extern DrawState draw_state;

int draw_open(void);
void draw_close(void);
void draw_quads(const Vertex *vertices, uint32_t count, const GX2Texture *texture, const GX2Sampler *sampler);  // No texture: only color.
void draw_clear(void);           // The scissor's area, to clear_color and the farthest depth.
uint32_t draw_new_frame(void);   // The memory for vertices is free again. Returns how many draws there were.
