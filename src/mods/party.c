// The party setup by the button Minus, and the press itself. Adapted from ff4tay-recomp's mods.c
// (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
#include "mods/party.h"

#include "log.h"
#include "mods/auto.h"
#include "mods/catalog.h"
#include "mods/choices.h"
#include "mods/erase.h"
#include "mods/maps.h"
#include "mods/minimap.h"
#include "mods/regs.h"
#include "mods/resume.h"
#include "mods/shortcuts.h"
#include "options.h"

// The button is read as the controller gives it, since the game sees Minus, ZL, ZR and the right stick of a Classic Controller as one.
// A press waits a few frames for the step being taken to end.
extern uint8_t g_lbl_801FB42C[];  // The Wii Remotes are 0x6c bytes on.
enum { REMOTE_KIND = 0x5c, CLASSIC = 2, CLASSIC_BUTTONS = 0x60, MINUS = 0x1000, PRESS_FRAMES = 12 };
enum { MAIN_MENU = 0, PARTY_SETUP = 14, REFUSED = 0x7d, NOBODY = 0xffffffff };
enum { MAP = 0x6c994, EVENT_LINE = 0x2c8, EVENT_AFTER = 0x2bc, LINE_AFTER = 0x2c0 };  // The last three, in the map.
enum { CAN_JOIN = 0x1b3c8, CHARACTERS = 40, LIST = 0x57c, STAYS = 0x80 };  // In the state of the game.
enum { PEOPLE = 0x368, PEOPLE_LIST = 0x36c, PERSON_KIND = 5, PERSON_CONDITION = 6, PERSON_VALUE = 7, IF_JOB = 8, MOST_PEOPLE = 256 };
static int press, opens;
uint32_t party_join;
static uint8_t met_before[MOST_PEOPLE];

int g_fn_800397CC(uint32_t game);  // Lists who can join, as the events that open the screen do.
int g_fn_80030120(uint32_t map, int value, uint32_t person, int kind, int who);

void hook_frame(uint32_t sounds) {
  static int before;
  uint32_t at = (uint32_t)g_lbl_801FB42C + 0x6c;
  int held = (word(byte(at + REMOTE_KIND) == CLASSIC ? at + CLASSIC_BUTTONS : at) & MINUS) != 0;
  uint32_t game = sounds - SOUND;
  catalog_frame(game), auto_frame(game), resume_frame(game), minimap_frame(game, choice(MINIMAP)), shortcuts_frame(game), erase_frame(game);
  if (held && !before) press = PRESS_FRAMES;
  else if (press) press--;
  before = held;
}

int minus_pressed(void) {
  if (press != PRESS_FRAMES) return 0;
  press = 0;
  return 1;
}

static uint32_t with_condition(uint32_t map, uint32_t n) {  // The record of a person who is only seen on one, or 0.
  if (n >= MOST_PEOPLE || n >= word(map + PEOPLE)) return 0;
  uint32_t person = word(word(map + PEOPLE_LIST) + 4 * n);
  return !byte(person + PERSON_KIND) && byte(person + PERSON_CONDITION) ? person : 0;
}

// The list ends with "remove", which is nobody. With only that there is no one to bring in, so the screen stays closed.
int hook_party_asked(Regs *g) {
  uint32_t map = g->r[28], game = word(map);
  if (g->r[3] || !g->r[27] || !press || !choice(PARTY_MINUS)) return 0;
  press = 0;
  for (int i = 0; i < 32; i++) if (party_join >> i & 1) put_byte(game + CAN_JOIN + i / 8, byte(game + CAN_JOIN + i / 8) | 1 << i % 8);
  if (g_fn_800397CC(game) <= 0 || word(game + LIST) == NOBODY) {
    log_line("party: no one to bring in");
    g_fn_80066B74((char *)game + SOUND, REFUSED);
    return 0;
  }
  put_word(map + EVENT_AFTER, NOBODY);  // Closing it goes on with this event: none, instead of the last one that used it.
  put_word(map + LINE_AFTER, word(map + EVENT_LINE));
  for (uint32_t n = 0, person; n < word(map + PEOPLE) && n < MOST_PEOPLE; n++) {
    if ((person = with_condition(map, n))) met_before[n] = g_fn_80030120(map, (int8_t)byte(person + PERSON_VALUE), person, IF_JOB, (int8_t)byte(person)) != 0;
  }
  log_line("party: opens");
  opens = 1, g->r[3] = 1;
  return 0;
}

int hook_party_screen(Regs *g) { return g->r[4] = opens ? PARTY_SETUP : MAIN_MENU, opens = 0; }

// When the screen closes, the game decides again who is seen on the map, and those without a condition always are. That brings back people
// that events had hidden. So here only those whose condition gives something else than before the screen opened change.
int hook_party_same(Regs *g) {
  uint32_t map = g->r[28], n = g->r[30], person = with_condition(map, n);
  if (word(map + EVENT_AFTER) != NOBODY) return maps_talk() == AT_CHALLENGE || (maps_talk() == ON_FALCON && !person);  // An event opened it.
  return !person || met_before[n] == (g->r[3] != 0);
}

// The game marks those who can't leave the party. Here that is also anyone missing from the list of who can join, as once out there would
// be no way to bring them back.
int hook_party_stays(Regs *g) {
  uint32_t game = word(g->r[27]), who = g->r[26];
  if (who < CHARACTERS && word(game + MAP + EVENT_AFTER) == NOBODY && !(byte(game + CAN_JOIN + who / 8) >> who % 8 & 1)) g->r[0] |= STAYS;
  return 0;
}

// The status there is shown with the Wii Remote's B, which no button of a Classic Controller stands for.
int hook_party_status(Regs *g) {
  if (!g->r[3] && choice(PARTY_STATUS) && minus_pressed()) g->r[3] = 1;
  return 0;
}
