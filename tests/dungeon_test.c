// The files and maps of the new Challenge Dungeon, made again from those on the card. See tests/test_dungeon.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <whb/proc.h>

#include "../src/mods/dungeon.c"

static uint8_t *read(const char *path, uint32_t *size) {
  FILE *file = fopen(path, "rb");
  uint8_t *data = malloc(0x100000);
  *size = 0;
  if (!file) return free(data), (uint8_t *)0;
  *size = fread(data, 1, 0x100000, file), fclose(file);
  return data;
}
static void write(const char *path, const uint8_t *data, uint32_t size) {
  FILE *file = fopen(path, "wb");
  if (file) fwrite(data, 1, size, file), fclose(file);
}

#define AT "fs:/vol/external01/ff4tay-dungeon/"
int main(void) {
  static const char *const files[][2] = {{"fld/message.dat", "message"}, {"btl/form.bin", "form"}, {"itemname.dat", "message"}};
  WHBProcInit();
  log_open();
  for (int on = 0; on < 2; on++) {
    char path[96];
    uint32_t size;
    choices_reset();
    choice_set(NEW_DUNGEON, on);
    for (int i = 0; i < 3; i++) {
      snprintf(path, sizeof path, AT "%s", files[i][1]);
      uint8_t *from = read(path, &size), *made = dungeon_file(files[i][0], from, &size);
      log_line("%s %s %s", files[i][0], on ? "on" : "off", made ? "made" : "left");
      snprintf(path, sizeof path, AT "%s.new", files[i][1]);
      if (made && i < 2) write(path, made, size);
      free(made), free(from);
    }
    choice_set(NEW_DUNGEON, !on);  // Changed with the tale open: it goes on as it was.
    for (int i = 0;; i++) {
      snprintf(path, sizeof path, AT "%d", i);
      uint8_t *map = read(path, &size);
      if (!map) break;
      uint32_t bytes = dungeon_map_bytes((uint32_t)map, size);
      uint8_t *to = calloc(1, bytes + 1);
      int written = dungeon_map_write((uint32_t)to, (uint32_t)map, size);
      snprintf(path, sizeof path, AT "%d.%s", i, on ? "on" : "off");
      write(path, written ? to : map, written ? bytes : size);
      if (written && to[bytes]) log_line("map %d: too long", i);
      free(to), free(map);
    }
  }
  log_line("dungeon: done");
  WHBProcShutdown();
  return 0;
}
