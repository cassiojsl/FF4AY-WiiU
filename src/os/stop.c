#include "stop.h"

#include <coreinit/thread.h>
#include <coreinit/time.h>

static volatile int asked, parked;

int stop_asked(void) { return asked; }

void stop_point(void) {
  if (!asked) return;
  parked = 1;
  for (;;) OSSleepTicks(OSSecondsToTicks(1));
}

int stop_wait(uint32_t milliseconds) {
  asked = 1;
  for (uint32_t i = 0; i < milliseconds && !parked; i++) OSSleepTicks(OSMillisecondsToTicks(1));
  return parked;
}
