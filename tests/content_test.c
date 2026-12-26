// Runs in Cemu by itself, without the game: see tests/test_content.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <whb/proc.h>

#include "cnt/content.h"
#include "log.h"

#define CHECK(condition) do { if (!(condition)) { log_line("content: line %d: %s", __LINE__, #condition); failed = 1; } } while (0)

int main(void) {
  int failed = 0;
  unsigned char data[64];
  WHBProcInit();
  log_open();
  const char *why = "";
  uint64_t title;
  Wad *game = wad_open("fs:/vol/external01/ff4tay-content/game.wad", &title, &why), *dlc = wad_open("fs:/vol/external01/ff4tay-content/dlc.wad", &title, &why);
  FILE *file_of_key = fopen("fs:/vol/external01/ff4tay-content/key.bin", "rb");
  uint8_t key[16];
  CHECK(game && dlc && file_of_key && fread(key, 1, 16, file_of_key) == 16);
  if (file_of_key) fclose(file_of_key);
  CHECK(!content_title_exists(TITLE_DLC) && content_open(TITLE_DLC, 2) == CONTENT_MISSING);
  CHECK(wad_unlock(game, key) && wad_unlock(dlc, key) && content_use(TITLE_GAME, game) && content_use(TITLE_DLC, dlc));
  CHECK(!content_use(TITLE_DLC, dlc) && !content_use(5, dlc));
  CHECK(content_title_exists(TITLE_GAME));
  CHECK(content_title_exists(TITLE_DLC));
  CHECK(!content_title_exists(0x0001000511111111ull));
  CHECK(content_open(TITLE_DLC, 99) == CONTENT_MISSING);
  int file = content_open(TITLE_DLC, 2);  // 112 bytes
  CHECK(file >= 0);
  CHECK(content_read(file, data, 32) == 32 && !memcmp(data, "\x55\xaa\x38\x2d", 4));
  CHECK(content_seek(file, 100, 0) == 100);
  CHECK(content_read(file, data, 64) == 12);
  CHECK(content_read(file, data, 64) == 0);
  CHECK(content_seek(file, -4, 2) == 108);
  int other = content_open(TITLE_GAME, 2);  // Two at once.
  CHECK(other >= 0 && other != file);
  CHECK(content_read(other, data, 4) == 4);
  CHECK(content_read(file, data, 64) == 4);
  CHECK(content_close(file) == 0);
  CHECK(content_close(file) == CONTENT_INVALID);
  CHECK(content_read(file, data, 4) == CONTENT_INVALID);
  CHECK(content_read(-1, data, 4) == CONTENT_INVALID);
  CHECK(content_close(other) == 0);
  for (int i = 0; i < 100; i++) {  // None is left open.
    file = content_open(TITLE_DLC, 2);
    CHECK(file >= 0);
    content_close(file);
  }
  log_line("content: %s", failed ? "failed" : "ok");
  while (WHBProcIsRunning()) {}
  WHBProcShutdown();
  return 0;
}
