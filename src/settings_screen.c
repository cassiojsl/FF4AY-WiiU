// The menu, as a line of the game's own Settings, in a story: that of the language, which is now in the menu.
#include <stdint.h>

#include "menu.h"
#include "mods/words.h"
#include "options.h"

typedef struct { char *game; uint32_t unknown[3]; int32_t at, in_window, unknown2, asking; } Screen;
enum { PITCH = 40, OURS = 5, FIRST_LINE = 0x3e, LAYER = 8, SCREEN_BUFFERS = 0x20000 + 0x3be8 };

int g_fn_80045BB8(char *game, uint32_t buttons, int player);  // Pressed now?
int g_fn_80045C38(char *game, uint32_t buttons, int player);  // Or held, now and then?
void g_fn_800676B4(char *drawing, int which, int width, int height);  // Makes the place a scene is drawn in, if it has another size.
extern uint32_t g_lbl_802A8D4C;  // How wide a scene is.

static int ours;  // Whether the hand is on our line.

// A map makes this when it is loaded, a little wider than the scene if that is narrow. Under Settings one stays loaded.
void fit_scene(char *drawing) {
  uint32_t *buffer = *(uint32_t **)(drawing + SCREEN_BUFFERS);
  uint32_t wide = g_lbl_802A8D4C;
  if (buffer) g_fn_800676B4(drawing, 0, wide == 320 ? wide + 16 : wide, buffer[0x3c / 4]);
}

// Before the screen's own turn, which it takes the place of if it returns 1.
int settings_screen_update(Screen *s) {
  char *game = s->game;
  if (menu_is_open()) return menu_update(game), 1;
  ours = s->at == OURS && !s->asking;
  if (!ours || g_fn_80045BB8(game, BACK, 0) || g_fn_80045C38(game, UP, 0) || g_fn_80045C38(game, DOWN, 0)) return 0;
  if (g_fn_80045BB8(game, OK, 0)) menu_open(0), g_fn_80066B74(game + SOUND, 0);
  return 1;  // Left and right would change the language.
}

// After the screen has drawn itself.
void settings_screen_menu(Screen *s) {
  if (menu_is_open()) menu_draw(s->game, LAYER);
}

static int top(void) { return (g_fn_800197AC() - 0x1cc) / 2; }

// The names of the lines, one by one, and then the language in the place of ours.
void g_settings_screen_name(char *drawing, const char *text, int x, int y, int layer, int color) {
  g_fn_80067F60(drawing, y == top() + FIRST_LINE + OURS * PITCH ? said("Options") : text, x, y, layer, color);
}
void g_settings_screen_language(void) {}

void g_settings_screen_about(char *drawing, const char *text, int x, int y, int layer, int color) {
  g_fn_80067BD0(drawing, ours ? said("Picture, sound and what this version adds.") : text, x, y, layer, color);
}
