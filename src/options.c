// The way into the menu at the title: by the entry the Wii's shop had there.
#include "options.h"

#include "menu.h"

// Places in the game's state, in bytes.
enum { SCREEN = 0x4e8, CHOSEN = 0x55c, ENTRY = 0x4f0, LENGTH = 0x564, ENTRIES = 0x57c };
enum { TITLE = 0, TITLE_MENU = 1, ADJUST_SCREEN = 0xb, SHOP = 3, ADJUST = 7, LAYER = 4 };

static int adjusting;  // The game's own Adjust Screen was opened from the menu, and comes back there.
static int leaving;  // For it, in this turn. The title draws once more before that has its window.

static uint32_t value(char *game, int place) { return *(uint32_t *)(game + place); }

// The title's menu without Adjust Screen, which is a line of ours. The game makes the list again now and then.
void options_list(char *game) {
  // The game asks for it by itself when it has no save yet. The TVs of the Wii U hardly need it.
  if (value(game, SCREEN) == ADJUST_SCREEN && !value(game, CHOSEN)) *(uint32_t *)(game + SCREEN) = TITLE;
  uint32_t *entries = (uint32_t *)(game + ENTRIES), *length = (uint32_t *)(game + LENGTH), *entry = (uint32_t *)(game + ENTRY);
  if (adjusting && entries[*entry] == ADJUST) entries[*entry] = SHOP;
  if (value(game, SCREEN) != TITLE_MENU) return;
  for (uint32_t i = 0; i < *length; i++) {
    if (entries[i] != ADJUST) continue;
    for (uint32_t j = i + 1; j < *length; j++) entries[j - 1] = entries[j];
    --*length;
    if (*entry > i || *entry == *length) --*entry;
  }
}

// Before the title's own turn, which it takes the place of if it returns 1.
int options_update(char *game) {
  options_list(game);
  if (value(game, SCREEN) != TITLE_MENU) return 0;
  if (adjusting) {
    adjusting = 0;
    menu_open(1);
    return 1;
  }
  if (!menu_is_open()) {
    if (!(value(game, PRESSED) & OK) || value(game, ENTRIES + 4 * value(game, ENTRY)) != SHOP) return 0;
    menu_open(1);
    g_fn_80066B74(game + SOUND, 0);
    return 1;
  }
  if (menu_update(game) != MENU_ADJUST) return 1;
  adjusting = leaving = 1;
  // The title opens it as if its entry had been chosen, and then has the shop's back.
  *(uint32_t *)(game + ENTRIES + 4 * value(game, ENTRY)) = ADJUST;
  return 0;
}

// After the title has drawn itself.
void options_draw(char *game) {
  // On the way to Adjust Screen and back the title has a frame of its own, white between two black ones.
  int between = leaving || (adjusting && value(game, SCREEN) != ADJUST_SCREEN);
  leaving = 0;
  if (between) menu_black(game, LAYER);
  else if (menu_is_open() && value(game, SCREEN) == TITLE_MENU) menu_draw(game, LAYER);
}
