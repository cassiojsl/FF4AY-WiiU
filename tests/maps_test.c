// The maps on the card, each as the game would have it. See tests/test_maps.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <whb/proc.h>

#include "../src/mods/maps.c"

uint32_t g_lbl_802A967C;  // The tale being played, in the game.

void g_fn_80011770(Block *made, uint32_t size) { made->at = (uint32_t)malloc(size), made->size = size; }
void g_fn_800118B0(Block *freed) { free((void *)freed->at); }

int main(void) {
  WHBProcInit();
  log_open();
  for (int on = 0; on < 2; on++) {
    choices_reset();
    choice_set(FALCON_PARTY, on), choice_set(CHALLENGE_PARTY, on), choice_set(CEODORE_DUNGEON, on), choice_set(MAP_MUSIC, on);
    for (int i = 0;; i++) {
      char path[96];
      snprintf(path, sizeof path, "fs:/vol/external01/ff4tay-maps/%d.map", i);
      FILE *file = fopen(path, "rb");
      if (!file) break;
      uint8_t *map = malloc(0x20000);
      uint32_t size = fread(map, 1, 0x20000, file);
      fclose(file);
      static Regs g;
      g.r[3] = (uint32_t)map, g.r[4] = size;
      hook_map(&g);
      snprintf(path, sizeof path, "fs:/vol/external01/ff4tay-maps/%d.%s", i, on ? "on" : "off");
      if ((file = fopen(path, "wb"))) fwrite((void *)g.r[3], 1, g.r[4], file), fclose(file);
      free((void *)g.r[3]);
      g.r[0] = NOBODY;
      hook_map_music(&g);
      log_line("map %d %s talk %d music %d", i, on ? "on" : "off", maps_talk(), (int)g.r[0]);
    }
  }
  log_line("maps: done");
  WHBProcShutdown();
  return 0;
}
