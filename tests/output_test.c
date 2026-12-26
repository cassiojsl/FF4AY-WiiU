// Runs in Cemu by itself: a tone of 440 Hz, a pause in its middle, and the end while it plays.
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <math.h>
#include <whb/proc.h>

#include "log.h"
#include "sound/output.h"
#include "sound/record.h"

static volatile uint32_t blocks;

static void tone(int16_t *out) {
  uint32_t at = blocks++ * OUTPUT_BLOCK;
  for (uint32_t i = 0; i < OUTPUT_BLOCK; i++) {
    float turn = (float)((at + i) * 440 % 32000) / 32000 * 6.2831853f;
    out[2 * i] = (int16_t)(10000 * sinf(turn)), out[2 * i + 1] = (int16_t)(10000 * cosf(turn));
  }
}

static void rest(int milliseconds) { OSSleepTicks(OSMillisecondsToTicks(milliseconds)); }

int main(void) {
  WHBProcInit();
  log_open();
  record_start(4);
  log_line("open %d", output_open(tone, 1));
  rest(500);
  uint32_t first = blocks;
  OSTime start = OSGetTime();
  rest(6000);
  log_line("pace %.1f a second", (blocks - first) * 1e6 / OSTicksToMicroseconds(OSGetTime() - start));
  record_tick();
  output_pause(1);
  rest(100);
  first = blocks;
  rest(500);
  log_line("in the pause %lu", (unsigned long)(blocks - first));
  record_start(1);
  output_pause(0);
  rest(1500);
  log_line("after it %lu", (unsigned long)(blocks - first));
  record_tick();
  log_line("late %lu", (unsigned long)output_late());
  output_close();
  first = blocks;
  rest(100);
  log_line("closed, %lu more", (unsigned long)(blocks - first));
  log_line("output: done");
  while (WHBProcIsRunning()) {}
  log_close();
  WHBProcShutdown();
  return 0;
}
