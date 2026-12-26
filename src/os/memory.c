// The two memories of the Wii, as two blocks the game's own heaps take from.
#include <coreinit/cache.h>
#include <coreinit/time.h>
#include <malloc.h>
#include <string.h>

#include "game.h"
#include "gx/textures.h"
#include "log.h"
#include "sound/mixer.h"

enum { MEM1_SIZE = 24 << 20, MEM2_SIZE = 52 << 20 };
static uint8_t *low1, *high1, *low2, *high2;

int memory_open(void) {
  low1 = memalign(64, MEM1_SIZE), low2 = memalign(64, MEM2_SIZE);
  if (!low1 || !low2) {
    log_line("panic: no memory for the game");
    return 0;
  }
  if (!textures_reachable(low1, MEM1_SIZE) || !textures_reachable(low2, MEM2_SIZE)) {
    log_line("panic: the game's memory is out of the reach of its textures");
    return 0;
  }
  memset(low1, 0, MEM1_SIZE), memset(low2, 0, MEM2_SIZE);
  mixer_allow(low1, MEM1_SIZE), mixer_allow(low2, MEM2_SIZE);
  high1 = low1 + MEM1_SIZE, high2 = low2 + MEM2_SIZE;
  return 1;
}

void *g_OSGetMEM1ArenaLo(void) { return low1; }
void *g_OSGetMEM1ArenaHi(void) { return high1; }
void *g_OSGetMEM2ArenaLo(void) { return low2; }
void *g_OSGetMEM2ArenaHi(void) { return high2; }
void g_OSSetMEM1ArenaLo(void *to) { low1 = to; }
void g_OSSetMEM2ArenaLo(void *to) { low2 = to; }
void *g_OSGetArenaLo(void) { return low1; }
void *g_OSGetArenaHi(void) { return high1; }
void g_OSSetArenaLo(void *to) { low1 = to; }

// On the Wii: forget what the cache has, since a chip wrote there. Here all that the game reads was written by the processor, or by
// functions of the system that see to it themselves, and forgetting would lose it: the state of the voices, 333 times a second.
void g_DCInvalidateRange(void *at, uint32_t size) { (void)at, (void)size; }
uint32_t memory_ticks;
void g_DCFlushRange(void *at, uint32_t size) {
  OSTick start = OSGetSystemTick();
  DCFlushRange(at, size), textures_changed(at, size);
  memory_ticks += OSGetSystemTick() - start;
}
void g_DCStoreRange(void *at, uint32_t size) {
  OSTick start = OSGetSystemTick();
  DCStoreRange(at, size), textures_changed(at, size);
  memory_ticks += OSGetSystemTick() - start;
}
