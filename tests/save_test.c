// Runs in Cemu by itself: the Wii's storage as the game uses it, on the SD card.
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <whb/proc.h>
#include <whb/sdcard.h>

#include "log.h"
#include "save/folder.h"

int g_NANDCreate(const char *, uint8_t, uint8_t), g_NANDOpen(const char *, uint32_t *, uint8_t), g_NANDClose(uint32_t *), g_NANDInit(void);
int g_NANDRead(uint32_t *, void *, uint32_t), g_NANDWrite(uint32_t *, const void *, uint32_t), g_NANDGetLength(uint32_t *, uint32_t *);
int g_NANDMove(const char *, const char *), g_NANDDelete(const char *), g_NANDCheck(uint32_t, uint32_t, uint32_t *);
void g_NANDInitBanner(uint8_t *, uint32_t, const uint16_t *, const uint16_t *);
const char *script_saves(void) { return "ff4tay-test-save"; }

static int bad;
#define CHECK(condition) do { if (!(condition)) { log_line("bad line %d: %s", __LINE__, #condition); bad = 1; } } while (0)
#define DONE(name) do { log_line("%s %s", bad ? "bad" : "ok", name); bad = 0; } while (0)
#define HOME FOLDER_HOME "/"

static uint8_t data[0x7000], back[0x7000];
static uint32_t info[0x8C / 4], length;
static char base[96];

static void raw(const char *name, const char *text) {
  char path[160];
  snprintf(path, sizeof path, "%s/%s", base, name);
  FILE *f = fopen(path, "wb");
  CHECK(f);
  if (f) fputs(text, f), fclose(f);
}

static int there(const char *name) {
  char path[160];
  struct stat about;
  snprintf(path, sizeof path, "%s/%s", base, name);
  return !stat(path, &about);
}

static int holds(const char *name, const char *text) {
  char got[32] = "";
  uint32_t i[0x8C / 4];
  char path[96];
  snprintf(path, sizeof path, HOME "%s", name);
  if (g_NANDOpen(path, i, 1)) return 0;
  int n = g_NANDRead(i, got, 31);
  g_NANDClose(i);
  return n == (int)strlen(text) && !memcmp(got, text, n);
}

static int put(const char *name, const void *from, uint32_t size) {
  char path[64];
  snprintf(path, sizeof path, "/tmp/%s", name);
  int result = g_NANDCreate(path, 0x30, 0);
  if (!result) result = g_NANDOpen(path, info, 2);
  if (result) return result;
  int written = g_NANDWrite(info, from, size);
  result = g_NANDClose(info);
  return written < 0 ? written : result ? result : g_NANDMove(path, FOLDER_HOME);
}

int main(void) {
  WHBProcInit();
  log_open();
  snprintf(base, sizeof base, "%s/%s", WHBGetSdCardMountPath(), script_saves());
  for (unsigned i = 0; i < sizeof data; i++) data[i] = i * 7 + (i >> 8);

  g_NANDInit();
  CHECK(folder_ready());
  CHECK(put("save0.bin", data, sizeof data) == 0);
  CHECK(g_NANDOpen(HOME "save0.bin", info, 1) == 0 && g_NANDGetLength(info, &length) == 0 && length == sizeof data);
  CHECK(g_NANDRead(info, back, sizeof back) == sizeof back && !memcmp(data, back, sizeof data) && g_NANDClose(info) == 0);
  CHECK(g_NANDClose(info) == -8 && g_NANDRead(info, back, 1) == -8);
  for (int i = 0; i < 20; i++) CHECK(g_NANDOpen(HOME "save0.bin", info, 1) == 0 && g_NANDClose(info) == 0);
  DONE("round");

  CHECK(put("save0.bin", "second", 6) == 0 && holds("save0.bin", "second") && !there("save0.bin.new") && !there("tmp/save0.bin"));
  DONE("over");

  CHECK(g_NANDOpen(HOME "save9.bin", info, 1) == -12 && g_NANDDelete(HOME "save9.bin") == -12);
  CHECK(g_NANDDelete(HOME "save0.bin") == 0 && !there("save0.bin"));
  DONE("missing");

  CHECK(g_NANDCreate(HOME "../../x", 0, 0) == -8 && g_NANDOpen(HOME "../../x", info, 1) == -8 && g_NANDCreate("/tmp/..", 0, 0) == -8);
  CHECK(g_NANDCreate("/shared2/x", 0, 0) == -8 && g_NANDMove("/tmp/x", "/shared2") == -8 && !there("../x"));
  DONE("outside");

  raw("a.bin", "old"), raw("tmp/a.bin", "ha");
  folder_open(base);
  CHECK(holds("a.bin", "old") && !there("tmp/a.bin"));
  DONE("cut_before");

  raw("b.bin.new", "new"), raw("a.bin.new", "newer");
  folder_open(base);
  CHECK(holds("b.bin", "new") && holds("a.bin", "newer") && !there("a.bin.new") && !there("b.bin.new"));
  DONE("cut_between");

  raw("tmp/c.bin", "left from before");
  CHECK(put("c.bin", "c", 1) == 0 && holds("c.bin", "c"));
  DONE("again");

  uint32_t answer = 9;
  CHECK(g_NANDCheck(0x23, 0x12, &answer) == 0 && answer == 0);
  folder_full = 1;
  CHECK(g_NANDCheck(0x23, 0x12, &answer) == 0 && answer == 4 && put("a.bin", "no", 2) == -1 && holds("a.bin", "newer"));
  folder_full = 0;
  CHECK(put("a.bin", "yes", 3) == 0 && holds("a.bin", "yes"));
  DONE("full");

  folder_full = 1;
  CHECK(!folder_open(base) && !folder_ready() && g_NANDCheck(1, 1, &answer) == 0 && answer == 4);
  folder_full = 0;
  CHECK(folder_open(base) && holds("a.bin", "yes") && !there("tmp/probe"));
  DONE("read_only");

  static const uint8_t nothing[0x7000];  // The game wipes a save it finds damaged. The first of the two is damaged, the second cut short.
  CHECK(put("save3.bin", data, sizeof data) == 0 && put("save3.bin", nothing, sizeof nothing) == 0);
  CHECK(there("save3.bin.bad") && holds("save3.bin.bad", "") == 0 && !there("save3.bin.bad2"));
  CHECK(put("save3.bin", nothing, sizeof nothing) == 0 && !there("save3.bin.bad2"));
  data[9]++;
  CHECK(put("save3.bin", data, sizeof data) == 0 && put("save3.bin", nothing, sizeof nothing) == 0 && there("save3.bin.bad2"));
  CHECK(put("savesus.bin", data, 0x3C00) == 0 && put("savesus.bin", nothing, 0x3C00) == 0 && !there("savesus.bin.bad"));
  raw("save4.bin", "short"), raw("system.bin", "odd");
  folder_open(base);
  CHECK(holds("save4.bin.bad", "short") && holds("save4.bin", "short") && holds("system.bin.bad", "odd") && !there("save3.bin.bad3"));
  folder_open(base);
  CHECK(!there("save4.bin.bad2"));
  DONE("kept");

  // No copy, no wipe. The game asks for a relative name to go before each save: that is not ours to do.
  char name[32];
  for (int i = 1; i < 10; i++) snprintf(name, sizeof name, i > 1 ? "save5.bin.bad%d" : "save5.bin.bad", i), raw(name, name);
  CHECK(put("save5.bin", data, sizeof data) == 0 && put("save5.bin", nothing, sizeof nothing) == -1);
  CHECK(g_NANDOpen(HOME "save5.bin", info, 1) == 0 && g_NANDRead(info, back, sizeof back) == sizeof back && !memcmp(data, back, sizeof data) && g_NANDClose(info) == 0);
  raw("save6.bin", "short");
  for (int i = 1; i < 10; i++) snprintf(name, sizeof name, i > 1 ? "save6.bin.bad%d" : "save6.bin.bad", i), raw(name, name);
  CHECK(put("save6.bin", data, sizeof data) == -1 && holds("save6.bin", "short") && g_NANDDelete("save6.bin") < 0 && there("save6.bin"));
  DONE("no_copy");

  // Two places in a file. Each is whole if it begins with '0' and its sum is right.
  static uint8_t two[0x7000], next[0x7000];
  for (int half = 0; half < 2; half++) {
    uint8_t *at = two + half * 0x3800, sum = 0;
    memcpy(at, data, 0x3000), at[0] = '0';
    for (int i = 1; i <= 0x1E80; i++) sum += at[i];
    at[0x37FF] = sum;
  }
  memcpy(next, two, sizeof two), memset(next, 1, 0x3800);
  CHECK(put("save7.bin", two, sizeof two) == 0 && put("save7.bin", next, sizeof next) == 0 && !there("save7.bin.bad"));  // Saved over, as ever.
  CHECK(put("save7.bin", two, sizeof two) == 0 && there("save7.bin.bad") && !there("save7.bin.bad2"));  // The first was damaged.
  memset(next, 0, sizeof next), memcpy(next, two, 0x3800);
  CHECK(put("save7.bin", next, sizeof next) == 0 && there("save7.bin.bad2"));  // The second is lost.
  CHECK(put("save7.bin", two, sizeof two) == 0 && !there("save7.bin.bad3"));   // There was nothing in it.
  DONE("halves");

  static uint8_t banner[0xF0A0 + 4];
  memset(banner, 0xAA, sizeof banner);
  g_NANDInitBanner(banner, 0x12345678, (const uint16_t[]){'F', 'F', 0}, (const uint16_t[]){0});
  CHECK(!memcmp(banner, "WIBN\x12\x34\x56\x78\0\0", 10) && !memcmp(banner + 0x20, "\0F\0F\0\0", 6) && !memcmp(banner + 0x60, "\0 \0\0", 4));
  CHECK(!banner[0xF09F] && banner[0xF0A0] == 0xAA);
  DONE("banner");

  char blocked[160];
  raw("wall", "x");
  snprintf(blocked, sizeof blocked, "%s/wall/save", base);
  CHECK(!folder_open(blocked) && !folder_ready());
  CHECK(put("a.bin", "x", 1) == -1 && g_NANDOpen(HOME "a.bin", info, 1) == -1 && g_NANDDelete(HOME "a.bin") < 0 && g_NANDCheck(1, 1, &answer) == 0 && answer == 4);
  DONE("no_folder");

  log_line("save test: end");
  while (WHBProcIsRunning()) OSSleepTicks(OSMillisecondsToTicks(16));
  log_close();
  WHBProcShutdown();
  return 0;
}
