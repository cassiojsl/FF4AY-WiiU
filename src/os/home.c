#include "home.h"

#include <coreinit/cache.h>
#include <coreinit/memfrmheap.h>
#include <coreinit/memory.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <proc_ui/procui.h>
#include <string.h>
#include <sysapp/launch.h>
#include <whb/proc.h>

#include "gx/target.h"
#include "log.h"
#include "script.h"
#include "sound/output.h"
#include "stop.h"

enum { PATIENCE = 10000 };  // Milliseconds. Between two frames there may be a long load.
static volatile int away, waiting, late, leaving;

static uint32_t release(void *context) {
  (void)context;
  away = 1;
  log_line("home: asked for");
  output_pause(1);
  int i = 0;
  while (i++ < PATIENCE && !waiting) OSSleepTicks(OSMillisecondsToTicks(1));
  for (i = 0; i < 20 && !output_rests(); i++) OSSleepTicks(OSMillisecondsToTicks(1));  // Or its end would go round in the HOME menu.
  log_line(output_rests() ? "home: the sound rests" : "home: the sound goes on");
  if (!stop_asked()) log_line(target_keep() ? "home: the picture is kept" : "home: no memory to keep the picture");  // Nothing draws now, or not for long: a load goes on.
  if (!waiting) late = 1;  // The screens go now. The game's thread finds out when it next draws, and clears this.
  log_line(waiting ? "home: the game waits" : "home: the game is busy");
  return 0;
}

static uint32_t acquire(void *context) {
  (void)context;
  if (!away) return 0;  // The first time, at the start.
  log_line("home: back");
  away = 0;
  while (waiting) OSSleepTicks(OSMillisecondsToTicks(1));
  output_pause(0);
  log_line("home: the game goes on");
  return 0;
}

void home_open(void) {
  ProcUIRegisterCallback(PROCUI_CALLBACK_RELEASE, release, 0, 100);
  ProcUIRegisterCallback(PROCUI_CALLBACK_ACQUIRE, acquire, 0, 100);
}

int home_late(void) { return late; }
static int drawing_again;

void home_point(void) {
  if (drawing_again) drawing_again = 0, log_line("home: a frame was drawn");
  if (!away && !late) return;
  if (away) {
    if (!late) target_away();
    waiting = 1;
    while (away && !stop_asked()) OSSleepTicks(OSMillisecondsToTicks(5));
  }
  if (!away) {
    target_back();
    log_line("home: the picture is back"), drawing_again = 1;
    if (late) log_line("home: the screens are given back");
    late = 0;
  }
  waiting = 0;
}

void home_leave(void) { leaving = 1; }

// As the menu does on the console, which has all of the fast memory for itself. Cemu leaves it alone.
static void taken(void) {
  uint32_t at = 0, bytes = 0;
  OSGetMemBound(OS_MEM1, &at, &bytes);  // What it returns says nothing in Cemu.
  if (!at || !bytes) return;
  memset((void *)at, 0xA5, bytes), DCFlushRange((void *)at, bytes);
  MEMCreateFrmHeapEx((void *)at, bytes, 0);  // It comes back as if nobody had taken any.
  log_line("the menu took %lu KB of fast memory", (unsigned long)bytes >> 10);
}

void home_tick(void) {
  static OSTime asked;
  if (leaving && !asked) SYSLaunchMenu(), asked = OSGetTime();  // The system then asks the game to end, like the HOME menu.
  if (asked && OSGetTime() - asked > (OSTime)OSSecondsToTicks(5)) log_line("home: the menu did not come"), WHBProcStopRunning();
  int close;
  int time = script_home(&close);
  if (!time) return;
  release(0);
  taken();
  OSSleepTicks(OSMillisecondsToTicks(time));
  if (close) WHBProcStopRunning();
  else acquire(0);
}
