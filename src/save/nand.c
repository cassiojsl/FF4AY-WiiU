// The Wii's storage, as files in the save's folder. The game writes to /tmp and moves the file home once it is whole.
#include <coreinit/time.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <whb/sdcard.h>

#include "folder.h"
#include "log.h"
#include "script.h"

enum { NAND_OK = 0, NAND_ACCESS = -1, NAND_INVALID = -8, NAND_TOO_MANY = -10, NAND_MISSING = -12 };
enum { NAND_READ = 1, BLOCK = 0x4000, NO_ROOM_ON_CONSOLE = 4, FILES = 8 };
static struct { FILE *file; int failed; } files[FILES];  // The game's own structure holds the number, from 1.

static OSTime began;

static FILE *at(const uint32_t *info) { return *info - 1 < FILES ? files[*info - 1].file : 0; }

int save_open(void) {
  if (folder_ready()) return 1;
  char path[96];
  const char *card = WHBGetSdCardMountPath(), *asked = script_saves();
  snprintf(path, sizeof path, "%s/%s", card ? card : "", asked ? asked : "wiiu/apps/ff4tay/save");
  return folder_open(path);
}

int g_NANDInit(void) { save_open(); return NAND_OK; }

int g_NANDGetHomeDir(char *out) { strcpy(out, FOLDER_HOME); return NAND_OK; }
int g_NANDGetCurrentDir(char *out) { return g_NANDGetHomeDir(out); }

int g_NANDCheck(uint32_t blocks, uint32_t count, uint32_t *answer) {
  (void)count;
  *answer = folder_ready() && folder_has_room(blocks * BLOCK) ? 0 : NO_ROOM_ON_CONSOLE;
  return NAND_OK;  // A failure here leaves the game on a black screen. Of no room it tells.
}

int g_NANDCreate(const char *path, uint8_t permissions, uint8_t attributes) {
  (void)permissions, (void)attributes;
  if (!folder_valid(path)) return NAND_INVALID;
  began = OSGetTime();
  FILE *file = folder_file(path, "wb");
  return file && !fclose(file) ? NAND_OK : NAND_ACCESS;
}

int g_NANDDelete(const char *path) {
  if (!folder_valid(path)) return NAND_INVALID;
  return folder_delete(path) ? NAND_OK : NAND_MISSING;
}

int g_NANDOpen(const char *path, uint32_t *info, uint8_t mode) {
  *info = 0;
  if (!folder_valid(path)) return NAND_INVALID;
  for (uint32_t i = 0; i < FILES; i++) {
    if (files[i].file) continue;
    files[i].file = folder_file(path, mode == NAND_READ ? "rb" : "r+b"), files[i].failed = 0;
    if (!files[i].file) return folder_ready() ? NAND_MISSING : NAND_ACCESS;
    *info = i + 1;
    return NAND_OK;
  }
  return NAND_TOO_MANY;
}

int g_NANDGetLength(uint32_t *info, uint32_t *length) {
  FILE *file = at(info);
  *length = 0;
  if (!file) return NAND_INVALID;
  long here = ftell(file), end;
  if (here < 0 || fseek(file, 0, SEEK_END) || (end = ftell(file)) < 0 || fseek(file, here, SEEK_SET)) return NAND_ACCESS;
  *length = (uint32_t)end;
  return NAND_OK;
}

int g_NANDRead(uint32_t *info, void *out, uint32_t length) {
  FILE *file = at(info);
  if (!file) return NAND_INVALID;
  size_t got = fread(out, 1, length, file);
  return ferror(file) ? NAND_ACCESS : (int)got;
}

int g_NANDWrite(uint32_t *info, const void *from, uint32_t length) {
  FILE *file = at(info);
  if (!file) return NAND_INVALID;
  if (folder_full || fwrite(from, 1, length, file) != length || fflush(file)) {
    files[*info - 1].failed = 1;
    log_line("save: could not write %lu bytes", (unsigned long)length);
    return NAND_ACCESS;  // For a full one the game would leave to the menu, and what was not saved with it.
  }
  return (int)length;
}

int g_NANDClose(uint32_t *info) {
  FILE *file = at(info);
  if (!file) return NAND_INVALID;
  int failed = files[*info - 1].failed;
  files[*info - 1].file = 0, *info = 0;
  return fclose(file) || failed ? NAND_ACCESS : NAND_OK;
}

// Always from /tmp to the title's folder, over the file that was there.
int g_NANDMove(const char *path, const char *folder) {
  if (!folder_valid(path) || strncmp(path, "/tmp/", 5) || strcmp(folder, FOLDER_HOME)) return NAND_INVALID;
  int moved = folder_replace(path + 5);
  if (moved) log_line("save: %s written in %lu ms", path + 5, (unsigned long)OSTicksToMilliseconds(OSGetTime() - began));
  else log_line("save: %s could not be replaced", path + 5);
  return moved ? NAND_OK : NAND_ACCESS;
}

// What the Wii's own menu shows of a save. The pictures in it are the game's work.
void g_NANDInitBanner(uint8_t *banner, uint32_t flags, const uint16_t *title, const uint16_t *subtitle) {
  static const uint16_t empty[] = {' ', 0};
  const uint16_t *texts[] = {*title ? title : empty, *subtitle ? subtitle : empty};
  memset(banner, 0, 0xF0A0);
  memcpy(banner, "WIBN", 4), memcpy(banner + 4, &flags, 4);
  for (int t = 0; t < 2; t++) {
    uint16_t *to = (uint16_t *)(banner + 0x20 + t * 0x40);
    for (int i = 0; i < 32 && texts[t][i]; i++) to[i] = texts[t][i];
  }
}
