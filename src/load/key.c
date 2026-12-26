#include "load/key.h"

#include <mbedtls/sha1.h>
#include <mocha/mocha.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "load/fetch.h"
#include "log.h"
#include "script.h"

static const uint8_t sha1[KEYS][20] = {
{0xEB, 0xEA, 0xE6, 0xD2, 0x76, 0x2D, 0x4D, 0x3E, 0xA1, 0x60, 0xA6, 0xD8, 0x32, 0x7F, 0xAC, 0x9A, 0x25, 0xF8, 0x06, 0x2B},
{0x10, 0x37, 0xD8, 0x80, 0x10, 0x2F, 0xF0, 0x21, 0xC2, 0x2B, 0xA8, 0xF5, 0xDF, 0x53, 0xD7, 0x98, 0xCF, 0x44, 0xDD, 0x0B}
};
static const char *const names[KEYS] = {"common-key.bin", "sd-key.bin"};
// A fixed state of the file, so that it can't change under us.
static const char *const page = "https://raw.githubusercontent.com/dolphin-emu/dolphin/07605bf67c6815510688ebf3e71583624c3bfab0/Source/Core/Core/IOS/IOSC.cpp";
enum { MOST = 0x100000, BOOTMII = 1024, BOOTMII_COMMON = 0x114 };

static int right(int which, const uint8_t key[16]) {
  uint8_t hash[20];
  mbedtls_sha1_ret(key, 16, hash);
  return !memcmp(hash, sha1[which], sizeof hash);
}

static int from_file(const char *folder, const char *name, long whole, long offset, int which, uint8_t key[16]) {
  char path[256];
  snprintf(path, sizeof path, "%s/%s", folder, name);
  FILE *file = fopen(path, "rb");
  if (!file) return 0;
  fseek(file, 0, SEEK_END);
  int ok = ftell(file) == whole && !fseek(file, offset, SEEK_SET) && fread(key, 1, 16, file) == 16 && right(which, key);
  fclose(file);
  log_line("key: %s %s", name, ok ? "is right" : "is not the key");
  return ok;
}

static int from_console(uint8_t key[16]) {
  static WiiUConsoleOTP otp;
  int ok = 0;
  if (Mocha_InitLibrary() != MOCHA_RESULT_SUCCESS) return 0;
  if (Mocha_ReadOTP(&otp) == MOCHA_RESULT_SUCCESS) memcpy(key, otp.wiiBank.commonKey, 16), ok = right(KEY_COMMON, key);
  memset(&otp, 0, sizeof otp);
  Mocha_DeInitLibrary();
  log_line("key: the console %s", ok ? "has it" : "did not give it");
  return ok;
}

int key_find(const char *folder, int which, uint8_t key[16]) {
  if (from_file(folder, names[which], 16, 0, which, key)) return 1;
  if (which == KEY_COMMON && (from_file(folder, names[which], BOOTMII, BOOTMII_COMMON, which, key) || from_file(folder, "keys.bin", BOOTMII, BOOTMII_COMMON, which, key))) return 1;
  if (which == KEY_COMMON && from_console(key)) return 1;
  memset(key, 0, 16);
  return 0;
}

int key_parse(const char *text, uint32_t size, int which, uint8_t key[16]) {
  uint32_t count = 0;
  for (uint32_t i = 0; i < size; i++) {
    char c = text[i];
    if (c == ' ' || c == ',' || c == '\n' || c == '\r' || c == '\t') continue;
    int high, low;
    #define DIGIT(c) ((c) >= '0' && (c) <= '9' ? (c) - '0' : ((c) | 32) >= 'a' && ((c) | 32) <= 'f' ? ((c) | 32) - 'a' + 10 : -1)
    if (c != '0' || size - i < 4 || text[i + 1] != 'x' || (high = DIGIT(text[i + 2])) < 0 || (low = DIGIT(text[i + 3])) < 0) {
      count = 0;
      continue;
    }
    if (count == 16) memmove(key, key + 1, 15), count = 15;
    key[count++] = high << 4 | low, i += 3;
    if (count == 16 && right(which, key)) return 1;
  }
  memset(key, 0, 16);
  return 0;
}

// A file of that name that is not the right key is the player's all the same: it goes aside. 0 if it could not.
static int make_way(const char *path) {
  char aside[272];
  struct stat about;
  if (stat(path, &about)) return 1;
  for (int i = 1; i < 10; i++) {
    snprintf(aside, sizeof aside, i > 1 ? "%s.bad%d" : "%s.bad", path, i);
    if (stat(aside, &about)) return !rename(path, aside);
  }
  return 0;
}

int key_fetch(const char *folder, int which, uint8_t key[16], const volatile int *stop) {
  char *text = malloc(MOST);
  if (!text) return 0;
  const char *asked = script_page();
  int32_t size = fetch_open() ? fetch(asked ? asked : page, text, MOST, stop) : -1;
  fetch_close();
  int ok = size > 0 && key_parse(text, (uint32_t)size, which, key);
  log_line("key: %s", ok ? "it was there" : "it was not there");
  if (size > 0) memset(text, 0, (size_t)size);
  free(text);
  if (ok) {
    char path[256];
    snprintf(path, sizeof path, "%s/%s", folder, names[which]);
    FILE *file = make_way(path) ? fopen(path, "wb") : 0;  // Not to be asked again. If it can't be kept, it will be.
    if (file) fwrite(key, 1, 16, file), fclose(file);
  }
  return ok;
}
