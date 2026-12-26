// Battles that go on by themselves. Adapted from ff4tay-recomp's mods.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
//
// Minus, which does nothing else in battle, turns it on and off, and it goes off once the battle ends. Whoever gets a turn attacks an enemy
// at random, as with Berserk but without its status, and the battle takes two steps for each one drawn. The sounds are played once a frame
// and the music on its own, so neither goes faster.
#include "mods/auto.h"

#include "log.h"
#include "mods/choices.h"
#include "mods/note.h"
#include "mods/party.h"
#include "mods/regs.h"
#include "options.h"

enum { BATTLE_MODE = 0xad8, NEXT_MODE = 0xadc, BATTLE_STAGE = 0xae8, FIGHTING = 1, TURNS = 2, COMMANDS_OPEN = 0xaf8, MEMBER = 0xb08 };  // In the battle.
enum { NUMBERS_SHOWN = 0x4108, NUMBERS_WORDS = 17, EFFECT = 4, OTHER_EFFECT = 8, NO_EFFECT = 0xfffffffe, PADS = 4 };
enum { STATES = 0x9c, DEFENDS = 0x200000, TARGET_ABILITY = 0x380, TARGET_KIND = 0x3a0, TARGET = 0x3c0, ROUND = 0x364, ROUNDS = 0x368, RANDOM_ENEMY = 6 };  // In a member.
enum { WIDE = 84, HIGH = 40, TOP = 54, LAYER = 9 };
static int on;

void g_PrepareCommand(uint32_t battle, uint32_t member, int command);  // Gives it one: 0 is Attack.
void g_fn_8007E460(uint32_t battle, int);                           // Closes the window of commands.
void g_fn_800794B0(uint32_t battle);                                // A step of it.

void auto_frame(uint32_t game) {
  enum { MODE = 0xa8, IN_BATTLE = 4 };
  if (!on || word(game + MODE) == IN_BATTLE) return;
  on = 0;
  log_line("auto battle: off");
}

static int is_on(void) { return on && choice(AUTO_BATTLE); }
static int turns_go_on(uint32_t battle) { return word(battle + BATTLE_MODE) == FIGHTING && word(battle + NEXT_MODE) == FIGHTING && word(battle + BATTLE_STAGE) == TURNS; }

static void attack(uint32_t battle, uint32_t member) {
  put_word(member + STATES, word(member + STATES) & ~(uint32_t)DEFENDS);  // As when the window of commands opens.
  put_word(member + TARGET_ABILITY, 0), put_word(member + TARGET_KIND, RANDOM_ENEMY), put_word(member + TARGET, 0);
  put_word(member + ROUND, 0), put_word(member + ROUNDS, 1);
  g_PrepareCommand(battle, member, 0);
  note.attacks++;
}

int hook_auto_turn(Regs *g) {
  if (!g->r[3] && is_on()) attack(g->r[26], g->r[27]), g->r[3] = 1;
  return 0;
}

int hook_auto_opens(Regs *g) {
  if (!is_on()) return 0;
  attack(g->r[3], g->r[4]);
  return 1;
}

int hook_auto_step(Regs *g) {
  uint32_t battle = g->r[31];
  if (choice(AUTO_BATTLE) && minus_pressed()) {
    on = !on;
    log_line("auto battle: %s", on ? "on" : "off");
    g_fn_80066B74((char *)word(battle) + SOUND, 0);
  }
  if (!is_on() || !turns_go_on(battle) || !word(battle + COMMANDS_OPEN)) return 0;
  uint32_t member = word(battle + MEMBER);
  if (member) g_fn_8007E460(battle, 0), attack(battle, member);
  return 0;
}

// One more step, but not after a sound is asked for, as there is only room for one a frame, nor with a button just pressed, which would
// count again.
int hook_auto_again(Regs *g) {
  uint32_t battle = g->r[31], game = word(battle);
  if (!is_on() || !turns_go_on(battle) || word(game + SOUND + EFFECT) != NO_EFFECT || word(game + SOUND + OTHER_EFFECT) != NO_EFFECT) return 0;
  for (uint32_t pad = 0; pad < PADS; pad++) if (word(game + PRESSED + 4 * pad)) return 0;
  for (uint32_t n = 0; n < NUMBERS_WORDS; n++) put_word(battle + NUMBERS_SHOWN + 4 * n, 0);  // The list of those to draw, made in each step.
  g_fn_800794B0(battle);
  return 0;
}

// The word goes under the bar of messages, up to its right end.
int hook_auto_shown(Regs *g) {
  uint32_t battle = g->r[31];
  if (!is_on() || !turns_go_on(battle)) return 0;
  char *game = (char *)word(battle), *drawing = game + DRAWING;
  int left = (g_fn_80019794() + g_fn_800197B4()) / 2 - WIDE;
  g_fn_80068EAC(drawing, 2, LAYER);
  g_fn_800438AC(game, left, TOP, WIDE, HIGH, LAYER, WHITE);
  g_fn_80067A78(drawing, "AUTO", left, TOP + 8, WIDE, LAYER, WHITE);
  g_fn_80068EAC(drawing, 0, LAYER);
  return 0;
}
