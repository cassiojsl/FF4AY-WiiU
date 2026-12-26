// The game's textures, decoded once and kept until they change or have long gone unused.
#pragma once
#include <gx2/sampler.h>
#include <gx2/texture.h>
#include <stdint.h>

void textures_load(const uint32_t object[8]);                          // GXTexObj, as the game's own functions build it.
void textures_load_palette(const uint32_t object[3], uint32_t name);  // GXTlutObj

// The one loaded last, ready to draw with. 0 if it can not be.
// `deep`: for a scene in perspective, whose far parts can't show all the dots.
const GX2Texture *textures_current(int deep, const GX2Sampler **sampler, float *width, float *height);

void textures_changed(const void *from, uint32_t bytes);  // The game wrote there. From any thread.

// That memory stands for a copy of the picture, which only the GPU has, until the game writes something else there.
void textures_copied(const void *to, uint32_t bytes, const GX2Texture *copy);

void textures_new_frame(void);                            // The GPU is done with all that was drawn before.
uint32_t textures_held(void);                             // In bytes.

int textures_reachable(const void *from, uint32_t bytes);  // Whether a GXTexObj can point there: it has 29 bits for the address.
