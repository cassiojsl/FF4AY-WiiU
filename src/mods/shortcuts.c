#include "mods/shortcuts.h"

#include <stdio.h>

#include "mods/choices.h"
#include "mods/regs.h"
#include "mods/words.h"
#include "options.h"
#include "os/controllers.h"

enum { STEP = 0xa8, ON_WORLD = 2, ON_MAP = 3 };                       // What the game is at.
enum { WORLD = 0x6a880 + 0xe80, WALKING = 1, MAP = 0x6c994 + 0x270 };  // And what each of these is: walking on the world, or with a menu on a map if not 0.
enum { FRAMES = 120, HIGH = 40, TOP = 20, AROUND = 24, LAYER = 9 };
static int shown;  // For how many frames more.
static ChoiceId which;

int g_fn_80067E90(char *drawing, const char *text);  // How wide it is.

static int walking(uint32_t game) {
  uint32_t step = word(game + STEP);
  return (step == ON_WORLD && word(game + WORLD) == WALKING) || (step == ON_MAP && !word(game + MAP));
}

static void change(uint32_t game, ChoiceId id, int value) {
  choice_set(id, value);
  which = id, shown = FRAMES;
  g_fn_80066B74((char *)game + SOUND, 0);
}

static void draw(char *game) {
  const Choice *c = &choices[which];
  char *drawing = game + DRAWING, text[96];
  snprintf(text, sizeof text, "%s: %s", said(c->name), said(c->values[choice(which) - c->first]));
  g_fn_80068EAC(drawing, 2, LAYER);
  int width = g_fn_80067E90(drawing, text) + 2 * AROUND, left = (g_fn_80019794() - width) / 2;
  g_fn_800438AC(game, left, TOP, width, HIGH, LAYER, WHITE);
  g_fn_80067A78(drawing, text, left, TOP + 8, width, LAYER, WHITE);
  g_fn_80068EAC(drawing, 0, LAYER);
}

void shortcuts_frame(uint32_t game) {
  static int often = ENCOUNTERS_NORMAL;  // What the battles go back to.
  uint32_t clicks = pad_clicks();
  if (choice(ENCOUNTERS) != ENCOUNTERS_NONE) often = choice(ENCOUNTERS);
  if (!walking(game)) clicks = 0;
  if (clicks & CLICK_LEFT) change(game, FAST_WALK, !choice(FAST_WALK));
  if (clicks & CLICK_RIGHT) change(game, ENCOUNTERS, choice(ENCOUNTERS) == ENCOUNTERS_NONE ? often : ENCOUNTERS_NONE);
  if (!shown) return;
  if (!walking(game)) shown = 1;
  else draw((char *)game);
  if (!--shown) choices_save();  // Not at each press: the card is slow.
}
