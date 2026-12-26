// Maps, the quicksave and the start. Adapted from ff4tay-recomp's mods.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
#include "log.h"
#include "mods/choices.h"
#include "mods/note.h"
#include "mods/regs.h"

// The table of the game that has how long a step takes: 50 walking (index 4) and 35 running (5). Walking gets 36 (8). Running gets 20, as
// the fastest in the table, 12, is too fast to steer. It has no 20, but the game only reads a word from there on by the index, and 182
// words on there is a constant 20 of the game's. If it is not where it was, 32 (3) does.
extern uint32_t g_lbl_801B9B68[];
enum { WALKING = 4, RUNNING = 5, WALKING_FASTER = 8, RUNNING_FASTER = 182, RUNNING_TIME = 20, RUNNING_OTHERWISE = 3 };

uint32_t step_time(uint32_t speed) {
  if (!choice(FAST_WALK) || (speed != WALKING && speed != RUNNING)) return speed;
  if (speed == WALKING) return WALKING_FASTER;
  return *(volatile uint32_t *)(g_lbl_801B9B68 + RUNNING_FASTER) == RUNNING_TIME ? RUNNING_FASTER : RUNNING_OTHERWISE;
}

// Held to run. With faster walking it is held to walk.
int hook_run(Regs *g) {
  if (choice(FAST_WALK)) g->r[3] = !g->r[3];
  return 0;
}

int hook_step(Regs *g) {
  uint32_t at = g->r[29] + 0x38;
  put_word(at, step_time(word(at)));
  return 0;
}

// The number drawn is from 0 to 254. The most here is half of the steps.
enum { MOST = 0x80 };
uint32_t encounter_rate(uint32_t rate) {
  int how = choice(ENCOUNTERS);
  return how == ENCOUNTERS_NONE ? 0 : how == ENCOUNTERS_HIGH && rate && rate < MOST ? MOST : rate;
}

int hook_encounter(Regs *g) {
  g->r[0] = encounter_rate(g->r[0]);
  note.steps++;
  if (g->r[3] < g->r[0]) note.battles++;
  return 0;
}

int hook_quicksave_mark(Regs *g) { return g->r[5] = (uint32_t)choice(KEEP_QUICKSAVE), 0; }
int hook_quicksave_equal(Regs *g) {
  if (choice(KEEP_QUICKSAVE)) g->r[3] = 0;
  return 0;
}

// Two Bands can only be learned in the story, and no event teaches them.
enum { BLIZZARA_STORM = 45, FLAME_ZAPPER = 50, ONLY_IN_STORY = 1 };
int hook_band_flags(Regs *g) {
  if (choice(HIDDEN_BANDS) && (g->r[10] == BLIZZARA_STORM || g->r[10] == FLAME_ZAPPER)) g->r[0] &= ~(uint32_t)ONLY_IN_STORY;
  return 0;
}

enum { LOADING = 8, LOGO_FRAMES = 0x4dc, LOADING_PART = 0x4e4 };
int hook_first_step(Regs *g) {
  if (!choice(SKIP_LOGOS)) return 0;
  put_word(g->r[3] + LOGO_FRAMES, 0), put_word(g->r[3] + LOADING_PART, 0);
  g->r[0] = LOADING;
  return 0;
}
