#include "text.h"

#include <stdio.h>
#include <string.h>

#include "gx/gx.h"
#include "os/settings.h"

enum { FINE = 2 };  // Places given in 480 lines, not 240.
extern int g_lbl_802A9684;  // Which
extern int g_lbl_802A966C, g_lbl_802A8D4C;  // Is it widescreen, and how many columns go with 240 lines?
void g_fn_80019984(int lines, int);  // Sets which.
extern uint32_t *g_lbl_802A960C;  // The game's state
void text_draw_as_is(void *unused, const char *text, int x, int y, uint32_t color);  // text.S

static char changed[1024];
static int storage;  // The message about room for saves was drawn in the frame that ends.

static int starts(const char *text, const char *with) { return !strncmp(text, with, strlen(with)); }

// "Wii" there is this console, not something else of that name.
static int names_console(const char *text, const char *at) {
  static const char *const others[] = {" Points", "\nPoints", " Shop", "\nShop", " Remote", "\nRemote", " U", "Connect"};
  for (unsigned i = 0; i < sizeof others / sizeof *others; i++) {
    if (starts(at + 3, others[i])) return 0;
  }
  return at - text < 9 || !starts(at - 9, "Boutique ");
}

// The Wii kept saves in its own memory, and says so when it can't. Here they are on the SD card. The game draws a text whole
// or line by line; the lines after the first are changed only under it, as others share their words.
static const char *about_saves(const char *text) {
  static const char first[] = "There is not enough available space in Wii system";
  static const struct { const char *line, *instead; } lines[] = {
    {first, "The saves can't be written to the SD card."},
    {"memory.", ""},
    {"Create ", "Make room on it, or see that it is in the"},
    {"Either move data", "Make room on it, or see that it is in the"},
    {"moving data to an SD Card", "console and not write-protected."},
    {"data to an SD Card", "console and not write-protected."},
    {"in the Wii console's Data", "Then start the game again."},
    {"console's Data Management", "Then start the game again."},
  };
  if (starts(text, "There is no more available space in Wii system memory.")) return "The game could not write to the SD card.";
  if (starts(text, "Return to the Wii Menu Data Management Screen")) return "Return to the Wii U Menu";
  if (starts(text, first)) {
    const char *second = strchr(text, '\n');
    if (second && !starts(second, "\nmemory.")) return 0;  // Of a download.
    storage = 1;
  }
  if (!storage) return 0;
  size_t used = 0;
  int changes = 0;
  for (const char *line = text; line; line = strchr(line, '\n') ? strchr(line, '\n') + 1 : 0) {
    const char *put = line;
    int length = (int)strcspn(line, "\n");
    for (unsigned i = 0; i < sizeof lines / sizeof *lines; i++) {
      if (starts(line, lines[i].line)) put = lines[i].instead, length = (int)strlen(put), changes = 1;
    }
    used += snprintf(changed + used, sizeof changed - used, "%s%.*s", used || line != text ? "\n" : "", length, put);
    if (used >= sizeof changed) return 0;
  }
  return changes ? changed : 0;
}

const char *text_for(const char *text) {
  const char *saves = about_saves(text);
  if (saves) return saves;
  if (!strcmp(text, "Purchase Add-On Content")) return "Options";  // The shop is gone; options.c takes its entry of the title.
  const char *at = strstr(text, "Wii");
  if (!at) return text;
  char *to = changed;
  for (const char *from = text; *from; from++) {
    if (to + 6 > changed + sizeof changed) return text;
    *to++ = *from;
    if (from == at + 2) {
      if (names_console(text, at)) *to++ = ' ', *to++ = 'U';
      at = strstr(from, "Wii");
    }
  }
  *to = 0;
  return changed;
}

void text_new_frame(void) { storage = 0; }

// Pixel letters have the shadow they had in the older games: black, to the right and down, joined to the letter at its corners, and a thin
// dark line on the other two sides. Dark ones, on light, need none. It is placed in 480 lines, as the game itself
// does with a text given in 240, and by the dots of the screen, of which each line has one and a half: two of them, for three of a dot of the
// letters, and one for the thin line.
void text_shadow(void *unused, const char *text, int x, int y, uint32_t color) {
  if (!settings_pixel() || (color >> 24) + (color >> 16 & 255) + (color >> 8 & 255) < 0x180) return;
  int lines = g_lbl_802A9684;
  if (lines != FINE) {
    x = x * (g_lbl_802A966C ? 854 : 640) / g_lbl_802A8D4C, y *= 2;
    g_fn_80019984(FINE, 0);
  }
  uint32_t *icons = (uint32_t *)(*(uint32_t *)g_lbl_802A960C + 0x20000 - 0x29dc), kept = *icons;
  *icons = 0;  // The pictures of buttons among the letters: left out, though not their room.
  static const int dots[] = {-1, 1, 2};
  for (int i = 0; i < 3; i++) {  // Each time it is drawn the game goes back to its own place.
    gx_move(dots[i] / 1.5f, dots[i] / 1.5f);
    text_draw_as_is(unused, text, x, y, dots[i] < 0 ? (color & 0xff) * 5 / 8 : color & 0xff);
  }
  *icons = kept;
  if (lines != FINE) g_fn_80019984(lines, 0);
}
