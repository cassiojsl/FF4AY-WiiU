#include "settings.h"

#include "mods/choices.h"

int settings_wide(void) { return choice(WIDESCREEN); }
int settings_soft(void) { return choice(FILTER) == FILTER_BILINEAR; }
int settings_pixel(void) { return choice(PIXEL_FONT) != FONT_SMOOTH; }
int settings_classic(void) { return choice(PIXEL_FONT) == FONT_CLASSIC; }

// The Wii's own settings, as the game asks for them.
int g_SCCheckStatus(void) { return 0; }  // Ready
int g_SCGetAspectRatio(void) { return settings_wide(); }
int g_SCGetSoundMode(void) { return 1; }  // Stereo
