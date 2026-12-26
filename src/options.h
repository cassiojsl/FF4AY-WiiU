// Of the game, for the menu and the screens it goes with: places in its state, in bytes, its buttons, its colors, and what it draws with.
#pragma once
#include <stdint.h>

enum { SOUND = 0x20000 - 0x21f8, DRAWING = 0x20000 - 0x2194, PRESSED = 0x48, REPEATED = 0x68 };
enum { OK = 0x100000, BACK = 0x400000, UP = 0x20000, DOWN = 0x80000, LEFT = 0x10000, RIGHT = 0x40000, SIDES = LEFT | RIGHT };
enum { WHITE = -1, GREY = 0x808080ff, BLACK = 0xff };
void g_fn_80066B74(char *sound, int which);
void g_fn_80067F60(char *drawing, const char *text, int x, int y, int layer, int color);
void g_fn_80067BD0(char *drawing, const char *text, int x, int y, int layer, int color);  // Of more than one line
void g_fn_80067A78(char *drawing, const char *text, int x, int y, int width, int layer, int color);  // Centered
void g_fn_800438AC(char *game, int x, int y, int width, int height, int layer, int colors);  // A window
void g_fn_800686E4(char *drawing, int x, int y, int width, int height, int layer, int color);  // A plain rectangle
void g_fn_80068EAC(char *drawing, int lines, int layer);  // 2 for places given in 480 lines, 0 for in 240
void g_fn_80014AD8(char *game, int x, int y, int layer, int, int);  // The hand
int g_fn_80019794(void);  // How wide the screen is,
int g_fn_800197AC(void);  // and how high.
int g_fn_800198C4(void);  // Where the part of the screen for windows begins,
int g_fn_800197B4(void);  // and how wide it is.

void fit_scene(char *drawing);  // settings_screen.c: after the shape of the screen changes with a map loaded.
