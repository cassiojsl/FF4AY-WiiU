// What drawing took, counted for the log, and pictures of the port over the game's.
#pragma once

#include <gx2/texture.h>
#include <stdint.h>

typedef struct {
  uint32_t ticks, draws, vertices;
} GxWork;
extern GxWork gx_work;

void gx_move(float x, float y);  // What is drawn until the game places it anew, by so much more than it says.
// Over all of this frame, in the places the game's menus use. The last four: which part of the texture.
void gx_picture(const GX2Texture *texture, float x, float y, float width, float height, float s0, float t0, float s1, float t1);
