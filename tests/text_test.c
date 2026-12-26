#include <string.h>
#include <whb/proc.h>

#include "gx/target.h"
#include "log.h"
#include "os/settings.h"
#include "text.h"

static int failed;
#define IS(got, want) do { if (strcmp(got, want)) failed = 1, log_line("line %d: %s", __LINE__, got); } while (0)
int settings_pixel(void) { return 0; }
int g_lbl_802A9684, g_lbl_802A966C, g_lbl_802A8D4C = 320;
void gx_move(float x, float y) { (void)x, (void)y; }
void g_fn_80019984(int lines, int other) { (void)lines, (void)other; }
uint32_t *g_lbl_802A960C;
void text_draw_as_is(void *u, const char *t, int x, int y, uint32_t c) { (void)u, (void)t, (void)x, (void)y, (void)c; }

int main(void) {
  WHBProcInit();
  log_open();
  const char *plain = "New Game";
  if (text_for(plain) != plain) failed = 1, log_line("copied for nothing");
  IS(text_for("Checking Wii system memory"), "Checking Wii U system memory");
  IS(text_for("Create %d blocks of free space in the Wii\nconsole's Data. Wii"), "Create %d blocks of free space in the Wii U\nconsole's Data. Wii U");
  IS(text_for("Impossible d'acc\351der \340 la console Wii."), "Impossible d'acc\351der \340 la console Wii U.");
  IS(text_for("Wii Points, des Wii\nPoints, the Wii Shop Channel, la Cha\356ne Boutique Wii, Wii Remote"),
     "Wii Points, des Wii\nPoints, the Wii Shop Channel, la Cha\356ne Boutique Wii, Wii Remote");
  IS(text_for("There is not enough available space in Wii system \nmemory.\nCreate 5 blocks of free space either by \nmoving data to an SD Card or deleting data \nin the Wii console's Data Management screen."),
     "The saves can't be written to the SD card.\n\nMake room on it, or see that it is in the\nconsole and not write-protected.\nThen start the game again.");
  text_new_frame();
  IS(text_for("memory."), "memory.");  // Line by line, and only under the first.
  IS(text_for("There is not enough available space in Wii system "), "The saves can't be written to the SD card.");
  IS(text_for("memory."), "");
  IS(text_for("Create 5 blocks of free space either by "), "Make room on it, or see that it is in the");
  text_new_frame();
  IS(text_for("There is not enough available space in Wii system\nmemory to download this content."), "There is not enough available space in Wii U system\nmemory to download this content.");
  IS(text_for("Return to the Wii Menu Data Management Screen"), "Return to the Wii U Menu");
  IS(text_for("There is no more available space in Wii system memory."), "The game could not write to the SD card.");
  text_new_frame();
  static char many[2000];
  for (int i = 0; i < 499; i++) memcpy(many + i * 4, "Wii ", 5);
  if (strncmp(text_for(many), "Wii", 3)) failed = 1;  // Too long to change: whole, and nothing written past the end.

  IS(text_for("Purchase Add-On Content"), "Options");
  const char *note = "* Adjusting the game's screen size\nfor your TV set is highly recommended.";
  if (text_for(note) != note) failed = 1, log_line("the note changed");
  log_line(failed ? "text: failed" : "text: ok");
  while (WHBProcIsRunning()) {}
  WHBProcShutdown();
  return 0;
}
