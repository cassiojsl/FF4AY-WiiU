// The functions the game's code is sent to, with registers and memory made up.
#include <string.h>
#include <whb/proc.h>

#include "log.h"
#include "mods/choices.h"
#include "mods/note.h"
#include "mods/regs.h"

static int failed;
static void is(int line, uint32_t got, uint32_t want) { if (got != want) failed = 1, log_line("line %d: %d, not %d", line, (int)got, (int)want); }
#define IS(got, want) is(__LINE__, (uint32_t)(got), (uint32_t)(want))

uint32_t g_lbl_801B9B68[200];
int hook_step(Regs *), hook_run(Regs *), hook_encounter(Regs *), hook_quicksave_mark(Regs *), hook_quicksave_equal(Regs *), hook_band_flags(Regs *), hook_first_step(Regs *);
int hook_spell_flags(Regs *), hook_sight_boss(Regs *), hook_scan_boss(Regs *), hook_bluff_boss(Regs *), hook_bluff_more(Regs *), hook_bluff_most(Regs *);
int hook_targets(Regs *), hook_turn_speed(Regs *), hook_band_speed(Regs *), hook_gauge(Regs *), hook_exp_shares(Regs *), hook_optimize(Regs *);
int hook_cover_kept(Regs *), hook_cover_mask(Regs *);

static uint32_t memory[0x1000];
static Regs g;
static int answer;
// Register `in` holds a value (or the memory at `place` from register `base` does). What register `out` is after it, with the choice off or on.
static uint32_t after(int (*hook)(Regs *), ChoiceId id, int value, int in, uint32_t given, int out) {
  for (int i = 0; i < 32; i++) g.r[i] = (uint32_t)memory;
  g.r[in] = given;
  choice_set(id, value);
  answer = hook(&g);
  return g.r[out];
}
static uint32_t with_word(int (*hook)(Regs *), ChoiceId id, int value, uint32_t place, uint32_t held, int in, uint32_t given, int out) {
  memory[place / 4] = held;
  return after(hook, id, value, in, given, out);
}

static uint32_t step(int on, uint32_t speed) {
  with_word(hook_step, FAST_WALK, on, 0x38, speed, 0, 0, 0);
  return memory[0x38 / 4];
}

int main(void) {
  WHBProcInit();
  log_open();
  choices_reset();
  for (uint32_t speed = 0; speed < 12; speed++) IS(step(0, speed), speed), IS(step(1, speed), speed == 4 ? 8 : speed == 5 ? 3 : speed);
  g_lbl_801B9B68[182] = 20, IS(step(1, 5), 182), IS(step(1, 182), 182);

  static const uint32_t rates[][4] = {{0, 0, 0, 0}, {5, 0, 5, 0x80}, {0x80, 0, 0x80, 0x80}, {200, 0, 200, 200}};
  for (int i = 0; i < 4; i++) for (int how = 0; how < 3; how++) IS(after(hook_encounter, ENCOUNTERS, how, 0, rates[i][0], 0), rates[i][how + 1]);

  IS(after(hook_quicksave_mark, KEEP_QUICKSAVE, 0, 5, 0, 5), 0), IS(after(hook_quicksave_mark, KEEP_QUICKSAVE, 1, 5, 0, 5), 1);
  IS(after(hook_quicksave_equal, KEEP_QUICKSAVE, 0, 3, 7, 3), 7), IS(after(hook_quicksave_equal, KEEP_QUICKSAVE, 1, 3, 7, 3), 0);
  for (uint32_t band = 40; band < 55; band++) {
    after(hook_band_flags, HIDDEN_BANDS, 0, 10, band, 0);
    choice_set(HIDDEN_BANDS, 1), g.r[0] = 0x81, hook_band_flags(&g), IS(g.r[0], band == 45 || band == 50 ? 0x80 : 0x81);
    choice_set(HIDDEN_BANDS, 0), g.r[0] = 0x81, hook_band_flags(&g), IS(g.r[0], 0x81);
  }
  IS(after(hook_run, FAST_WALK, 0, 3, 0, 3), 0), IS(after(hook_run, FAST_WALK, 0, 3, 1, 3), 1);  // Held to run,
  IS(after(hook_run, FAST_WALK, 1, 3, 0, 3), 1), IS(after(hook_run, FAST_WALK, 1, 3, 1, 3), 0);  // or to walk.
  IS(after(hook_first_step, SKIP_LOGOS, 0, 0, 1, 0), 1), IS(after(hook_first_step, SKIP_LOGOS, 1, 0, 1, 0), 8);

  static const struct { ChoiceId id; uint32_t spell; } bosses[] = {{PIERCING_SIGHT, 12}, {ANALYZE, 13}, {PAYBACK_WAVE, 238}};
  for (int i = 0; i < 3; i++) {
    for (uint32_t spell = 0; spell < 256; spell++) {
      IS(with_word(hook_spell_flags, bosses[i].id, 1, 0x374, spell, 5, 0x11, 5), spell == bosses[i].spell ? 0x91 : 0x11);
      IS(with_word(hook_spell_flags, bosses[i].id, 0, 0x374, spell, 5, 0x11, 5), 0x11);
    }
  }
  IS(after(hook_sight_boss, PIERCING_SIGHT, 0, 0, 1, 0), 1), IS(after(hook_sight_boss, PIERCING_SIGHT, 1, 0, 1, 0), 0);
  IS(after(hook_scan_boss, ANALYZE, 0, 0, 1, 0), 1), IS(after(hook_scan_boss, ANALYZE, 1, 0, 1, 0), 0);
  IS(after(hook_bluff_boss, BLUFF, 0, 0, 1, 0), 1), IS(after(hook_bluff_boss, BLUFF, 1, 0, 1, 0), 0);
  IS(after(hook_bluff_more, BLUFF, 0, 23, 3, 23), 3), IS(after(hook_bluff_more, BLUFF, 1, 23, 3, 23), 13);
  after(hook_bluff_most, BLUFF, 0, 0, 9, 23), IS(answer, 0);
  IS(after(hook_bluff_most, BLUFF, 1, 0, 9, 23), 9), IS(answer, 1), IS(after(hook_bluff_most, BLUFF, 1, 0, 40, 23), 16);

  static const struct { ChoiceId id; uint32_t command; } all[] = {{PRESSURE, 0x1f}, {ILLUSIONS, 0x2d}};
  for (int i = 0; i < 2; i++) {
    for (uint32_t command = 0; command < 64; command++) {
      IS(with_word(hook_targets, all[i].id, 1, 0xb0c, command, 0, 4, 0), command == all[i].command ? 12 : 4);
      IS(with_word(hook_targets, all[i].id, 1, 0xb0c, command, 0, 2, 0), 2);
      IS(with_word(hook_targets, all[i].id, 0, 0xb0c, command, 0, 4, 0), 4);
    }
  }
  IS(after(hook_turn_speed, ATB, 0, 0, 20, 0), 20), IS(after(hook_turn_speed, ATB, 1, 0, 20, 0), 30), IS(after(hook_turn_speed, ATB, 1, 0, 1, 0), 20);
  IS(after(hook_band_speed, ATB, 0, 0, 20, 0), 20), IS(after(hook_band_speed, ATB, 1, 0, 20, 0), 40);
  IS(with_word(hook_gauge, CTB, 1, 0xaf8, 1, 0, 9, 0), 0), IS(with_word(hook_gauge, CTB, 1, 0xaf8, 0, 0, 9, 0), 9), IS(with_word(hook_gauge, CTB, 0, 0xaf8, 1, 0, 9, 0), 9);
  IS(after(hook_exp_shares, FULL_EXP, 0, 5, 4, 5), 4), IS(after(hook_exp_shares, FULL_EXP, 1, 5, 4, 5), 1);
  after(hook_optimize, OPTIMIZE_EMPTIES, 0, 3, 7, 3), IS(answer, 0), IS(after(hook_optimize, OPTIMIZE_EMPTIES, 1, 3, 7, 3), 0), IS(answer, 1);

  after(hook_cover_kept, BAND_COVER, 0, 0, 0, 0), IS(answer, 0), after(hook_cover_kept, BAND_COVER, 1, 0, 0, 0), IS(answer, 1);
  IS(after(hook_cover_mask, BAND_COVER, 0, 0, 0xff9dffff, 0), 0xff9dffff), IS(after(hook_cover_mask, BAND_COVER, 1, 0, 0xff9dffff, 0), 0xff9fffff);

  log_line(failed ? "mods: failed" : "mods: ok");
  log_close();
  WHBProcShutdown();
  return 0;
}
