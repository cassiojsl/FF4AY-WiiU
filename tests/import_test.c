// Runs in Cemu by itself: see tests/test_import.py, which leaves the exports on the card. The key is made up.
#include <stdio.h>
#include <string.h>
#include <whb/proc.h>
#include <whb/sdcard.h>

#include "log.h"
#include "save/folder.h"
#include "save/import.h"

int main(void) {
  WHBProcInit();
  log_open();
  uint8_t key[16];
  for (int i = 0; i < 16; i++) key[i] = i * 7 + 3;
  for (int i = 0; i < 64; i++) {
    char path[256], folder[96];
    snprintf(path, sizeof path, "%s/ff4tay-import/%d.bin", WHBGetSdCardMountPath(), i);
    snprintf(folder, sizeof folder, "%s/ff4tay-import/%d", WHBGetSdCardMountPath(), i);
    FILE *file = fopen(path, "rb");
    if (!file) break;
    fclose(file);
    folder_open(folder);
    const char *why = "";
    int wanted = import_wanted(), done = wanted ? import_wii_save(path, key, &why) : 0;
    if (!done) import_drop();
    log_line("import %d: %s %s", i, !wanted ? "not wanted" : done == IMPORT_HALF ? "half" : done ? "done" : "refused", why);
  }
  log_line("import: end");
  while (WHBProcIsRunning()) {}
  log_close();
  WHBProcShutdown();
  return 0;
}
