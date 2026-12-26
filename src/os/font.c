// The letters of the Wii itself, which the game's English text is written with. They are not in the game: letters.c has others,
// which the game unpacks as it did the Wii's.
#include <stdint.h>
#include <string.h>

#include "letters.h"
#include "settings.h"

enum { WESTERN_AT = 0x1FCF00 };  // In the Wii's boot memory, of which the game reads nothing else.

extern uint8_t *g_lbl_802A9610;  // The letters, unpacked,
extern uint32_t g_lbl_802A9614;  // and how high a line of them is.
int g_OSInitFont(void *to);
void textures_changed(const void *from, uint32_t bytes);

extern int g_lbl_802A8D44;  // How wide the game draws the letters, in percent: 90.

static int smooth;

int g___OSReadROM(uint8_t *to, uint32_t bytes, uint32_t at) {
  uint32_t size, from = at - WESTERN_AT;
  const uint8_t *font = letters(&size);
  g_lbl_802A8D44 = settings_classic() ? 72 : settings_pixel() ? 74 : 90;  // These are wider, and the lines were written to fit the others.
  memset(to, 0, bytes);
  smooth = at >= WESTERN_AT && !settings_pixel();
  if (at >= WESTERN_AT && from < size) memcpy(to, font + from, bytes < size - from ? bytes : size - from);
  return 1;
}

enum { FONT_BYTES = 0x20120 };  // As much as the game keeps for them.

void font_again(void) {
  g_OSInitFont(g_lbl_802A9610);
  g_lbl_802A9614 = *(uint16_t *)(g_lbl_802A9610 + 0x12);
  textures_changed(g_lbl_802A9610, FONT_BYTES);
}

int font_has(uint32_t address) { return address - ((uint32_t)g_lbl_802A9610 & 0x1FFFFFFF) < FONT_BYTES; }
int font_has_smooth(uint32_t address) { return smooth && font_has(address); }
