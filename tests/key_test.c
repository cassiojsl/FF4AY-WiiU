// Runs in Cemu by itself: see tests/test_start.py. No real key is in it: these are to be refused.
#include <stdio.h>
#include <string.h>
#include <whb/proc.h>
#include <whb/sdcard.h>

#include "load/key.h"
#include "log.h"

#define CHECK(condition) do { if (!(condition)) log_line("bad: line %d: %s", __LINE__, #condition); } while (0)

int main(void) {
  WHBProcInit();
  log_open();
  uint8_t key[16];
  static char text[65536];
  char path[256];
  static const char other[] = "{{0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0F, 0x10}}, 0x";
  CHECK(!key_parse(other, sizeof other - 1, KEY_COMMON, key) && !key_parse("", 0, KEY_COMMON, key) && !key_parse("0x", 2, KEY_SD, key));
  for (int i = 0; i < 16; i++) CHECK(!key[i]);
  snprintf(path, sizeof path, "%s/ff4tay-key-test.txt", WHBGetSdCardMountPath());
  FILE *file = fopen(path, "r");  // Written by the test: both real ones, among other bytes, as in the page.
  uint32_t size = file ? fread(text, 1, sizeof text, file) : 0;
  if (file) fclose(file);
  CHECK(size > 0);
  CHECK(key_parse(text, size, KEY_COMMON, key));
  CHECK(key_parse(text, size, KEY_SD, key));
  CHECK(!key_parse(text, strstr(text, "HERE") - text - 10, KEY_COMMON, key));  // Cut in the middle of it.
  log_line("key: done");
  while (WHBProcIsRunning()) {}
  log_close();
  WHBProcShutdown();
  return 0;
}
