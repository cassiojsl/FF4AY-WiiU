// The picture the game draws, larger than the Wii's, and its way to the TV and the GamePad. Everything here counts in the
// game's own units: 640 across and 456 down for the whole screen.
#pragma once
#include <gx2/texture.h>
#include <stdint.h>

// What the picture took, counted for the log: waiting for the chip that draws, and for the screens. In ticks.
typedef struct { uint32_t drawing, screens; } TargetWork;
extern TargetWork target_work;

int target_open(int wide);  // 16:9, or 4:3 between black bars. 0 if there is no memory for it.
void target_shape(int wide);  // The same, at any time.
void target_close(void);

void target_bind(void);  // Draws go to it from here on.
void target_zoom(float across, float down);  // Draws, and copies, so many times larger. For parts that are copied and stretched.
void target_scene(uint32_t width, uint32_t height);  // The same for a scene of that size: as high as the screen, and all its dots are equal.
void target_original(float *across, float *down);  // The zoom at which a pixel of the game is one of ours.
void target_viewport(float x, float y, float width, float height, float near, float far);
void target_scissor(uint32_t x, uint32_t y, uint32_t width, uint32_t height);

// A copy of part of the picture, as sharp as that is. `name` tells copies apart: a new one takes the place of the last with that
// name. Then clears that part, if asked to. 0 if there is no memory.
const GX2Texture *target_copy(uint32_t x, uint32_t y, uint32_t width, uint32_t height, const void *name, int clear);

// Where 0 to 1 across what was copied is in the copy: times `scale`, then plus `shift`. A scene can be wider than the screen, and its copy
// lacks what is lost at the sides. Drawn in a scene again, each dot has to come back to its place. On the screen it is as good as whole.
void target_copy_across(const GX2Texture *copy, float *scale, float *shift);

// If that is a copy of the picture, how many of its pixels a dot of the game has, or 0 if that is not a whole number, and where the first begins.
int target_copy_dots(const GX2Texture *copy, float *dot, float *from);

// For a filter that needs more than the copy: a picture with one pixel for each of the copy's dots, drawn with FILTER_GLOW.
// Only once for each copy. draw_state says how the copy is, as for the filter itself. 0 if there is no memory.
const GX2Texture *target_found(const GX2Texture *copy, int filter);

// A scene with lines in it, for dots that large, goes into the picture. The GamePad has fewer rows than those need, so its picture is then drawn
// apart, and what is drawn from here on leaves its mark (see draw.h). 0 if it has to do with the TV's.
int target_lined(float dot);
int target_marking(void);

void target_present(int clear);  // The picture is ready. Goes on from an empty one if asked to.
void target_away(void);  // The system takes the screens: nothing is drawn or shown until target_back.
void target_back(void);
int target_keep(void);  // While away: the picture is in a memory the system takes for itself. target_back has it again. 0 without memory for it.
void target_swap(int black);     // Shows the last one that was ready, or black.

void target_slow(int on);  // For the tests: the picture in the memory everything else is in.
void target_hurry(void);  // For the tests: does not wait for the screens any more.

// Writes the next picture that is ready, 1280 x 720 with its bars, to a BMP file. The GamePad's too, if it is drawn apart: <name>-gamepad.bmp.
void target_capture(const char *path);
