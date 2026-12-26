// Runs in Cemu by itself: ff4tay.ini, when the card fails or the power goes.
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <whb/proc.h>
#include <whb/sdcard.h>

#include "log.h"
#include "mods/choices.h"

static int bad;
#define CHECK(condition) do { if (!(condition)) { log_line("bad line %d: %s", __LINE__, #condition); bad = 1; } } while (0)
static char path[256], new[256], text[16384];

static void put(const char *where, const char *what) {
  FILE *file = fopen(where, "w");
  if (file) fputs(what, file), fclose(file);
}
static const char *get(void) {
  FILE *file = fopen(path, "r");
  text[file ? fread(text, 1, sizeof text - 1, file) : 0] = 0;
  if (file) fclose(file);
  return text;
}
static int exists(const char *where) { struct stat s; return !stat(where, &s); }

int main(void) {
  WHBProcInit();
  log_open();
  snprintf(path, sizeof path, "%s/ff4tay.ini", WHBGetSdCardMountPath()), snprintf(new, sizeof new, "%s.new", path);

  put(path, "widescreen=0\n"), choices_open();
  CHECK(choice(WIDESCREEN) == 0 && strstr(get(), "widescreen=0\n") && strstr(text, "volume="));
  // Nothing changed: the file is left alone, whatever it is by then.
  put(path, "as it was\n"), choices_save();
  CHECK(!strcmp(get(), "as it was\n"));

  // The new one can't be written: the old one stays whole, and it is tried again.
  mkdir(new, 0777), choice_set(WIDESCREEN, 1), choices_save();
  CHECK(!strcmp(get(), "as it was\n"));
  rmdir(new), choices_save();
  CHECK(strstr(get(), "widescreen=1\n") && !exists(new));

  // Read whole, it is not written again as the game starts.
  mkdir(new, 0777), choices_open(), rmdir(new);
  CHECK(choice(WIDESCREEN) == 1);
  put(path, "as it was\n"), choices_save();
  CHECK(!strcmp(get(), "as it was\n"));

  // The power went between taking the old one away and naming the new.
  remove(path), put(new, "widescreen=0\n"), choices_open();
  CHECK(choice(WIDESCREEN) == 0 && !exists(new) && strstr(get(), "widescreen=0\n"));
  // And before it: the new one may be half written.
  put(new, "widesc"), choices_open();
  CHECK(choice(WIDESCREEN) == 0 && strstr(get(), "widescreen=0\n"));

  log_line(bad ? "choices file: failed" : "choices file: ok");
  log_close();
  WHBProcShutdown();
  return 0;
}
