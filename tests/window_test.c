// Runs in Cemu by itself: see tests/test_window.py. Draws windows into memory and leaves them on the card.
#include <stdio.h>
#include <stdlib.h>
#include <whb/proc.h>
#include <whb/sdcard.h>

#include "load/window.h"
#include "log.h"

static int pixel;
int settings_pixel(void) { return pixel; }
int settings_classic(void) { return pixel == 2; }

static void leave(const char *name, const char *text) {
  char path[256];
  uint32_t *tv = calloc(WINDOW_TV, 4), *drc = calloc(WINDOW_DRC, 4);
  window_draw(tv, drc, text);
  snprintf(path, sizeof path, "%s/ff4tay-window-%s.bin", WHBGetSdCardMountPath(), name);
  FILE *file = fopen(path, "wb");
  if (file) fwrite(tv, 4, WINDOW_TV, file), fwrite(drc, 4, WINDOW_DRC, file), fclose(file);
  if (name[0] == 'k') {
    uint32_t *large = calloc(WINDOW_LARGE, 4);
    window_enlarge(large, tv);
    snprintf(path, sizeof path, "%s/ff4tay-window-large.bin", WHBGetSdCardMountPath());
    file = fopen(path, "wb");
    if (file) fwrite(large, 4, WINDOW_LARGE, file), fclose(file);
    free(large);
  }
  free(tv), free(drc);
}

int main(void) {
  WHBProcInit();
  log_open();
  leave("game", "Welcome to the Training Classroom. Here, you can\nlearn basic gameplay and get some vital battle tips.");
  leave("key", "The Wii common key is missing.\n\nPress A to get it from the Dolphin project's page, or put it in common-key.bin.");
  leave("long", "The WAD is damaged: Final_Fantasy_IV_The_After_Years_with_a_name_that_has_no_spaces_and_goes_on_and_on_and_on_for_longer_than_a_line.wad. "
                "Copy it again.\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\nToo far.\x01\xff");
  pixel = 2;
  leave("classic", "The Wii common key is missing.\n\nPress A to get it from the Dolphin project's page, or put it in common-key.bin.");
  pixel = 1;
  leave("pixel", "The Wii common key is missing.\n\nPress A to get it from the Dolphin project's page, or put it in common-key.bin.");
  log_line("window: done");
  while (WHBProcIsRunning()) {}
  log_close();
  WHBProcShutdown();
  return 0;
}
