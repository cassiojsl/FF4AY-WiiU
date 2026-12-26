#include "script.h"

#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <stdio.h>
#include <string.h>
#include <whb/proc.h>
#include <whb/sdcard.h>

#include "gx/target.h"
#include "log.h"
#include "save/folder.h"
#include "mods/note.h"
#include "mods/party.h"
#include "mods/planet.h"
#include "sound/record.h"

enum { MOST = 1024 };
typedef struct { uint32_t frame, buttons, frames; char what[8], name[32]; } Order;
static Order orders[MOST];
static uint32_t count, now;
static int active, silent;
static char saves[32], folder[64], page[96], answers[16];
static volatile int home_time, home_close;
static int console = -1;

void script_open(void) {
  char line[128];
  const char *card = WHBGetSdCardMountPath();
  snprintf(line, sizeof line, "%s/ff4tay-test.txt", card ? card : "");
  FILE *file = fopen(line, "r");
  if (!file) return;
  silent = 1;
  while (count < MOST && fgets(line, sizeof line, file)) {
    Order *o = &orders[count];
    unsigned long frame, buttons = 0, frames = 0;
    if (sscanf(line, "%lu %7s", &frame, o->what) != 2) continue;
    if (!strcmp(o->what, "saves")) {
      sscanf(line, "%*u %*s %31s", saves);
      continue;
    }
    if (!strcmp(o->what, "folder")) {
      sscanf(line, "%*u %*s %63s", folder);
      continue;
    }
    if (!strcmp(o->what, "console")) {
      sscanf(line, "%*u %*s %d", &console);
      continue;
    }
    if (!strcmp(o->what, "page")) {
      sscanf(line, "%*u %*s %95s", page);
      continue;
    }
    if (!strcmp(o->what, "answer")) {
      sscanf(line, "%*u %*s %15s", answers);
      continue;
    }
    if (!strcmp(o->what, "loud")) {
      silent = 0;
      continue;
    }
    active = 1;
    if (!strcmp(o->what, "shot") && sscanf(line, "%*u %*s %31s", o->name) != 1) continue;
    if (!strcmp(o->what, "press") || !strcmp(o->what, "pad")) {
      if (sscanf(line, "%*u %*s %lx %lu", &buttons, &frames) != 2) continue;
    }
    if (!strcmp(o->what, "join") && sscanf(line, "%*u %*s %lx", &buttons) != 1) continue;
    if (!strcmp(o->what, "record") && sscanf(line, "%*u %*s %lu", &frames) != 1) continue;
    if (!strcmp(o->what, "home") || !strcmp(o->what, "busy")) {
      if (sscanf(line, "%*u %*s %lu %31s", &frames, o->name) < 1) continue;
    }
    o->frame = frame, o->buttons = buttons, o->frames = frames;
    count++;
  }
  fclose(file);
  log_line("script: %lu orders", (unsigned long)count);
}

void script_frame(uint32_t frame) {
  now = frame;
  for (const Order *o = orders; o < orders + count; o++) {
    if (o->frame != frame) continue;
    if (!strcmp(o->what, "shot")) {
      char path[256];
      snprintf(path, sizeof path, "%s/ff4tay-%s.bmp", WHBGetSdCardMountPath(), o->name);
      target_capture(path);
    } else if (!strcmp(o->what, "full")) {
      folder_full = 1;
    } else if (!strcmp(o->what, "home")) {
      home_close = !strcmp(o->name, "close"), home_time = (int)o->frames;
    } else if (!strcmp(o->what, "record")) {
      record_start(o->frames);
    } else if (!strcmp(o->what, "busy")) {
      OSSleepTicks(OSMillisecondsToTicks(o->frames));
    } else if (!strcmp(o->what, "fast")) {
      target_hurry();
    } else if (!strcmp(o->what, "slow") || !strcmp(o->what, "quick")) {
      target_slow(o->what[0] == 's');
    } else if (!strcmp(o->what, "note")) {
      note_write();
    } else if (!strcmp(o->what, "part2")) {
      planet_test = 1;
    } else if (!strcmp(o->what, "join")) {
      party_join = o->buttons;
    } else if (!strcmp(o->what, "quit")) {
      log_line("script: quit");
      WHBProcStopRunning();
    }
  }
}

const char *script_folder(void) { return *folder ? folder : 0; }
int script_console(void) { return console; }
const char *script_page(void) { return *page ? page : 0; }

int script_answer(void) {
  static int given;
  char c = given < (int)sizeof answers ? answers[given] : 0;
  if (!c) return -1;
  given++;
  return c == 'a' ? 1 : c == 'b' ? 2 : 0;
}

int script_silent(void) { return silent; }
int script_active(void) { return active; }

static uint32_t held(const char *what) {
  uint32_t buttons = 0;
  for (const Order *o = orders; o < orders + count; o++) {
    if (!strcmp(o->what, what) && now >= o->frame && now - o->frame < o->frames) buttons |= o->buttons;
  }
  return buttons;
}

uint32_t script_remote(void) { return held("press"); }
uint32_t script_gamepad(void) { return held("pad"); }

static int past(const char *what) {
  for (const Order *o = orders; o < orders + count; o++) {
    if (!strcmp(o->what, what) && now >= o->frame) return 1;
  }
  return 0;
}

int script_has_remote(void) { return past("press") && !past("gone"); }
int script_has_gamepad(void) { return past("pad"); }

int script_home(int *close) {
  int time = home_time;
  *close = home_close, home_time = 0;
  return time;
}

const char *script_saves(void) { return *saves ? saves : 0; }
