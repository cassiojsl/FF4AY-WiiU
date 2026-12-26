// Runs in Cemu by itself, without the game: see tests/test_wad_console.py, which writes what is to be read, and what should be there.
#include <coreinit/time.h>
#include <malloc.h>
#include <mbedtls/sha1.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <whb/proc.h>
#include <whb/sdcard.h>

#include "load/lz.h"
#include "load/wad.h"
#include "log.h"

#define CHECK(condition) do { if (!(condition)) { log_line("bad: line %d: %s", __LINE__, #condition); } } while (0)

static void hex(const uint8_t *data, uint32_t size, char out[41]) {
  uint8_t hash[20];
  mbedtls_sha1_ret(data, size, hash);
  for (int i = 0; i < 20; i++) sprintf(out + i * 2, "%02x", hash[i]);
}

int main(void) {
  WHBProcInit();
  log_open();
  char path[256], line[256], word[128], expected[41], found[41];
  unsigned long index, offset, bytes;
  long result;
  uint8_t key[16];
  Wad *wad = 0;
  int reads = 0;
  snprintf(path, sizeof path, "%s/ff4tay-wad-test.txt", WHBGetSdCardMountPath());
  FILE *orders = fopen(path, "r");
  while (orders && fgets(line, sizeof line, orders)) {
    if (sscanf(line, "open %127s", word) == 1) {
      const char *why = "";
      if (wad) wad_close(wad);
      snprintf(path, sizeof path, "%s/%s", WHBGetSdCardMountPath(), word);
      uint64_t title;
      wad = wad_open(path, &title, &why);
      if (!wad) log_line("open %s: %s", word, why);
      else log_line("open %s: %016llx", word, (unsigned long long)wad_title(wad));
    } else if (sscanf(line, "key %127s", word) == 1) {
      snprintf(path, sizeof path, "%s/%s", WHBGetSdCardMountPath(), word);
      FILE *file = fopen(path, "rb");
      CHECK(file && fread(key, 1, 16, file) == 16);
      if (file) fclose(file);
      CHECK(wad && wad_unlock(wad, key));
    } else if (sscanf(line, "read %lu %lu %lu %ld %40s", &index, &offset, &bytes, &result, expected) == 5) {
      uint8_t *out = malloc(bytes + 33);
      memset(out, 0xEE, bytes + 33);
      int got = wad_read(wad, index, offset, out + 1, bytes);  // Not aligned, as the game's are not always.
      hex(out + 1, got > 0 ? got : 0, found);
      if (got != result || strcmp(found, expected)) log_line("bad: read %lu %lu %lu: %d, not %ld", index, offset, bytes, got, result);
      for (int i = got > 0 ? got : 0; i < (int)bytes + 32; i++) {
        if (out[1 + i] != 0xEE) {
          log_line("bad: read %lu %lu %lu: wrote past the end", index, offset, bytes);
          break;
        }
      }
      free(out), reads++;
    } else if (sscanf(line, "check %lu %ld", &index, &result) == 2) {
      if (wad_check(wad, index) != result) log_line("bad: check %lu", index);
    } else if (sscanf(line, "unpack %lu %40s", &index, expected) == 2) {
      uint32_t size = wad_size(wad, index), out_size = 0;
      uint8_t *packed = malloc(size);
      CHECK(wad_read(wad, index, 0, packed, size) == (int)size);
      OSTime start = OSGetTime();
      uint8_t *out = lz_decompress(packed, size, &out_size);
      CHECK(out);
      if (out) hex(out, out_size, found);
      CHECK(out && !strcmp(found, expected));
      log_line("unpacked %lu bytes in %lu ms", (unsigned long)out_size, (unsigned long)OSTicksToMilliseconds(OSGetTime() - start));
      free(out);
      for (uint32_t cut = 64; cut < size; cut = cut * 3 + 1) {  // The last few bytes only fill up a line.
        uint8_t *part = malloc(size - cut);  // By itself, so that reading past its end shows.
        memcpy(part, packed, size - cut);
        CHECK(!lz_decompress(part, size - cut, &out_size));
        free(part);
      }
      free(packed);
    }
  }
  static const uint8_t before[] = {0x11, 8, 0, 0, 0x40, 'a', 0x20, 0x01};  // From before the start.
  static const uint8_t good[] = {0x11, 5, 0, 0, 0x40, 'a', 0x30, 0x00};
  static const uint8_t past[] = {0x11, 3, 0, 0, 0x40, 'a', 0x30, 0x00};  // More than it says it is.
  static const uint8_t other[] = {0x10, 5, 0, 0, 0x40, 'a', 0x30, 0x00}, huge[] = {0x11, 0xFF, 0xFF, 0xFF, 0x00};
  uint32_t size = 0;
  uint8_t *out = lz_decompress(good, sizeof good, &size);
  CHECK(out && size == 5 && !memcmp(out, "aaaaa", 5));
  free(out);
  CHECK(!lz_decompress(before, sizeof before, &size));
  CHECK(!lz_decompress(past, sizeof past, &size));
  CHECK(!lz_decompress(other, sizeof other, &size));
  CHECK(!lz_decompress(huge, sizeof huge, &size));
  CHECK(!lz_decompress(good, 3, &size));
  if (wad) wad_close(wad);
  if (orders) fclose(orders);
  log_line("wad: done, %d reads", reads);
  while (WHBProcIsRunning()) {}
  log_close();
  WHBProcShutdown();
  return 0;
}
