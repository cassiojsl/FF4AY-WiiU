// Battles. Adapted from ff4tay-recomp's mods.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
#include "mods/choices.h"
#include "mods/note.h"
#include "mods/regs.h"

// Piercing Sight casts Dispel, and Analyze casts Libra: each gets the mark of the spells that affect bosses, and is not told who is one.
enum { DISPEL = 12, LIBRA = 13, PAYBACK = 238, AFFECTS_BOSSES = 0x80, SPELL = 0x374 };
int hook_spell_flags(Regs *g) {
  uint32_t spell = word(g->r[28] + SPELL);
  if ((spell == DISPEL && choice(PIERCING_SIGHT)) || (spell == LIBRA && choice(ANALYZE)) || (spell == PAYBACK && choice(PAYBACK_WAVE))) g->r[5] |= AFFECTS_BOSSES;
  return 0;
}

static int no_boss(Regs *g, ChoiceId id) {
  if (choice(id)) g->r[0] = 0;
  return 0;
}
int hook_sight_boss(Regs *g) { return no_boss(g, PIERCING_SIGHT); }
int hook_scan_boss(Regs *g) { return no_boss(g, ANALYZE); }
int hook_bluff_boss(Regs *g) { return no_boss(g, BLUFF); }

// The Intellect Bluff gives: as many as the times it worked and 2 more, and 6 at most. With the mod 12 more, and 16.
enum { MORE = 12 - 2, MOST = 16 };
int hook_bluff_more(Regs *g) {
  if (choice(BLUFF)) g->r[23] += MORE;
  return 0;
}
int hook_bluff_most(Regs *g) {
  if (!choice(BLUFF)) return 0;
  g->r[23] = (int32_t)g->r[0] > MOST ? MOST : g->r[0];
  return 1;
}

// With one enemy chosen, the hand can go on to all of them if the command has this bit.
enum { COMMAND = 0xb0c, PRESSURE_COMMAND = 0x1f, ILLUSIONS_COMMAND = 0x2d, ONE_ENEMY = 4, ALL_ENEMIES = 8 };
int hook_targets(Regs *g) {
  uint32_t command = word(g->r[30] + COMMAND);
  int more = (command == PRESSURE_COMMAND && choice(PRESSURE)) || (command == ILLUSIONS_COMMAND && choice(ILLUSIONS));
  if (more && g->r[0] & ONE_ENEMY) g->r[0] |= ALL_ENEMIES;
  return 0;
}

// A turn takes the party's average speed over one's own. With this, the slow wait less and the fast more.
static int speed(Regs *g, uint32_t more) {
  if (choice(ATB)) g->r[0] = (g->r[0] + more) >> 1;
  return 0;
}
int hook_turn_speed(Regs *g) { return speed(g, 40); }
int hook_band_speed(Regs *g) { return speed(g, 60); }

enum { COMMANDS_OPEN = 0xaf8 };
int hook_gauge(Regs *g) {
  uint32_t open = word(g->r[26] + COMMANDS_OPEN);
  if (open && choice(CTB)) g->r[0] = 0;
  if (open) note.waiting++, note.gauges += g->r[0];
  return 0;
}

int hook_exp_shares(Regs *g) {
  note.exp = g->r[0], note.shares = g->r[5];
  if (choice(FULL_EXP)) g->r[5] = 1;
  return 0;
}

// Those who join a Band that another one chose stop covering their ally; the one who chose it, and whoever uses any other command, don't.
// With this no one does: whom they cover is kept, and so is the bit of it in the mask of what is forgotten.
int hook_cover_kept(Regs *g) { return (void)g, choice(BAND_COVER); }
int hook_cover_mask(Regs *g) {
  if (choice(BAND_COVER)) g->r[0] |= 0x20000;
  return 0;
}

int hook_optimize(Regs *g) {
  if (!choice(OPTIMIZE_EMPTIES)) return 0;
  g->r[3] = 0;
  return 1;
}
