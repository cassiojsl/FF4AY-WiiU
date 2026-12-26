// Runs in Cemu by itself, without the game: threads, messages, mutexes, alarms and clocks as the game calls them.
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <whb/proc.h>

#include "game.h"
#include "log.h"
#include "os/shadow.h"
#include "os/stop.h"
#include "os/ticks.h"
#include <coreinit/interrupts.h>

int g_OSCreateThread(void *, void *, void *, void *, uint32_t, int, uint16_t);
int g_OSResumeThread(void *);
int g_OSIsThreadTerminated(void *);
int g_fn_800BC6B4(void *, int *);
void g_OSInitMessageQueue(void *, void *, int);
int g_OSSendMessage(void *, void *, int);
int g_OSJamMessage(void *, void *, int);
int g_OSReceiveMessage(void *, void **, int);
void g_fn_800BA06C(void *), g_fn_800BA0A4(void *), g_fn_800BA180(void *);
void g_OSCreateAlarm(void *), g_OSCancelAlarm(void *);
void g_OSSetAlarm(void *, uint64_t, void *);
void g_OSSetPeriodicAlarm(void *, uint64_t, uint64_t, void *);
uint64_t g_OSGetTime(void);

static int failed;
#define CHECK(condition) do { if (!(condition)) { log_line("system: line %d: %s", __LINE__, #condition); failed = 1; } } while (0)

// As small as the game's own, with a guard after each: ours must not write there.
static uint32_t thread[0x318 / 4], queue[0x20 / 4 + 1], mutex[0x18 / 4 + 1], alarm[0x30 / 4 + 1], messages[2];
static const uint32_t guard_value = 0x5AFE5AFE;
static volatile int counter, rings;
static void *rung;

static uint32_t worker(uint32_t rounds) {
  void *message;
  uint32_t sum = 0;
  for (uint32_t i = 0; i < rounds; i++) {
    g_OSReceiveMessage(queue, &message, 1);
    sum += (uint32_t)message;
    g_fn_800BA0A4(mutex);
    int before = counter;
    OSYieldThread();
    counter = before + 1;
    g_fn_800BA180(mutex);
  }
  return sum;
}

static void ring(void *which) { rung = which, rings++; }

// From the three cores at once: every one must see the same objects, each set up before anyone gets it.
enum { OBJECTS = 200 };
static uint32_t *seen[3][OBJECTS];
static volatile int unready, uninterruptible;
static OSThread racers[3];
static uint8_t racer_stacks[3][0x4000] __attribute__((aligned(32)));

static void set_up(void *object) {
  int enabled = OSDisableInterrupts();  // Cemu's OSIsInterruptEnabled always says no.
  OSRestoreInterrupts(enabled);
  if (!enabled) uninterruptible++;
  *(uint32_t *)object = guard_value;
}

static int race(int core, void *argument) {
  (void)argument;
  for (int i = 0; i < OBJECTS; i++) {
    seen[core][i] = shadow((void *)(0x1000 + 4 * i), SHADOW_MUTEX, 64, set_up);
    if (*seen[core][i] != guard_value) unready++;
  }
  return 0;
}

static volatile uint32_t spins;
static void spinner(uint32_t argument) {
  (void)argument;
  for (;;) {
    stop_point();
    spins++;
    OSSleepTicks(OSMillisecondsToTicks(1));
  }
}

int main(void) {
  WHBProcInit();
  log_open();
  const uint32_t guard = 0x12345678;
  queue[8] = mutex[6] = alarm[12] = guard;

  CHECK(ticks_to_wii(62156250) == 60750000 && ticks_from_wii(60750000) == 62156250);
  CHECK(ticks_to_wii(1ull << 60) > ticks_to_wii((1ull << 60) - 1000));  // No overflow.
  uint64_t start = g_OSGetTime();
  OSSleepTicks(OSMillisecondsToTicks(100));
  uint64_t passed = g_OSGetTime() - start;
  CHECK(passed >= 6000000 && passed < 12000000);  // 0.1 s is 6,075,000.

  void *got = 0;
  g_OSInitMessageQueue(queue, messages, 2);
  CHECK(!g_OSReceiveMessage(queue, &got, 0));
  CHECK(g_OSSendMessage(queue, (void *)1, 0) && g_OSJamMessage(queue, (void *)2, 0));
  CHECK(!g_OSSendMessage(queue, (void *)3, 0));  // Full.
  CHECK(g_OSReceiveMessage(queue, &got, 0) && got == (void *)2);
  CHECK(g_OSReceiveMessage(queue, &got, 0) && got == (void *)1);

  g_fn_800BA06C(mutex);
  for (int again = 0; again < 2; again++) {  // The game uses the same thread object more than once.
    int result = 0;
    counter = 0;
    CHECK(g_OSCreateThread(thread, worker, (void *)10, 0, 0x1000, 16, 0));
    g_OSResumeThread(thread);
    for (int i = 1; i <= 10; i++) g_OSSendMessage(queue, (void *)i, 1);
    CHECK(g_fn_800BC6B4(thread, &result) && result == 55);
    CHECK(counter == 10 && g_OSIsThreadTerminated(thread));
  }

  g_OSCreateAlarm(alarm);
  g_OSSetAlarm(alarm, 60750, ring);  // 1 ms
  OSSleepTicks(OSMillisecondsToTicks(50));
  CHECK(rings == 1 && rung == alarm);
  g_OSSetPeriodicAlarm(alarm, g_OSGetTime(), 607500, ring);  // Each 10 ms
  OSSleepTicks(OSMillisecondsToTicks(200));
  g_OSCancelAlarm(alarm);
  int stopped = rings;
  CHECK(stopped >= 10 && stopped <= 24);
  OSSleepTicks(OSMillisecondsToTicks(50));
  CHECK(rings == stopped);
  CHECK(queue[8] == guard && mutex[6] == guard && alarm[12] == guard);
  for (int i = 0; i < 3; i++) {
    OSCreateThread(&racers[i], race, i, 0, racer_stacks[i] + sizeof racer_stacks[i], sizeof racer_stacks[i], 16, 1 << i);
  }
  for (int i = 0; i < 3; i++) OSResumeThread(&racers[i]);
  for (int i = 0; i < 3; i++) OSJoinThread(&racers[i], 0);
  CHECK(!unready);
  CHECK(!uninterruptible);
  for (int i = 0; i < OBJECTS; i++) CHECK(seen[0][i] == seen[1][i] && seen[1][i] == seen[2][i]);

  CHECK(g_OSCreateThread(thread, spinner, 0, 0, 0x1000, 16, 1));
  g_OSResumeThread(thread);
  OSSleepTicks(OSMillisecondsToTicks(50));
  CHECK(spins > 0);
  CHECK(stop_wait(1000));  // Parked at its next stop_point.
  uint32_t last = spins;
  OSSleepTicks(OSMillisecondsToTicks(50));
  CHECK(spins == last);
  log_line("system: %s", failed ? "failed" : "ok");
  while (WHBProcIsRunning()) {}
  WHBProcShutdown();
  return 0;
}
