// Back to the Blue Planet. Adapted from ff4tay-recomp's crystals_return.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
//
// The Crystal inside the Lunar Whale, in Part 2 of The Crystals, takes the party to the world map of Part 1. The game only goes from Part 1
// to Part 2 by starting the next tale. Between Parts 2, 3 and 4 it writes the whole game in a slot of its own in memory, changes the tale and
// reads it again: this uses that way for 2 -> 1 and back. The story of each part uses the same flags, chests and counters for other things,
// so those of Part 2 are taken out meanwhile and given back later. The planet is as after the end of Part 1: its flags say that all has
// happened, and the scenes and battles of its story are off. What is taken from its chests is remembered, also in the saved games. The Lunar
// Whale waits beside Baron: going in leads back to the moon. A game saved there also keeps what belongs to the moon.
#include "mods/planet.h"

#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "mods/choices.h"
#include "mods/regs.h"

enum { PART_1 = 9, PART_2 = 10 };
extern uint32_t g_lbl_802A967C;  // The tale being played.
enum { SLOTS_AT = 0x86498, SAVED_SLOTS = 30, CHANGE_SLOT = 31, USED = 0x30, SUM_BYTES = 0x1e80, SUM_AT = 0x37ff };
enum { TALE_OF_SLOT = 0x85b5c + 0x38 };  // In system.bin, a byte for each saved game.
// In a slot: flags, chests and counters, then the last maps, and where the ships are (8 of 5 bytes: map (2), direction, x, y).
enum { STORY = 0x1d22, STORY_END = 0x1dae, FLAGS_1 = 0x1d26, FLAGS_1_BYTES = 64, SHIPS = 0x1e54, SHIP_BYTES = 5, SHIPS_END = SHIPS + 8 * SHIP_BYTES, FALCON = 2, LUNAR_WHALE = 3 };
enum { RECORDS = 0x1844, RECORD_BYTES = 0x26c, MOST_LEVEL = 0x248, CHARACTERS = 40, FUSOYA = 10, GOLBEZ_THEN = 11, TOP = 99 };

enum { TO_MOON = 551, SHIP = 0x1648 };  // A map of Part 1, that of its end.
static enum { STAYS, GOES, COMES_BACK } moving;
static int has_text;  // The game reads the texts as a tale opens, so the choice counts as it was then.
static int visiting, landing;  // On the planet; back on the moon, until its map is there.
static uint8_t moon[SHIPS_END - STORY];

// The story of the planet as it was left, known since the first visit. In a saved game it goes in the part
// that the game leaves at zero and out of its sum: a mark, the bytes and their own sum.
enum { ROOM = 0x3200, ROOM_MARK = 0x43525631 };
static uint8_t planet[STORY_END - STORY];
static int planet_known;
// In one saved on the planet, what belongs to the moon goes next, in the same way.
enum { MOON_ROOM = 0x3300, MOON_MARK = 0x43525632 };

static void write_room(uint32_t at, uint32_t mark, const uint8_t *what, uint32_t size, int used) {
  uint32_t sum = 0;
  put_word(at, used ? mark : 0);
  for (uint32_t i = 0; i < size; i++) put_byte(at + 4 + i, used ? what[i] : 0), sum += used ? what[i] : 0;
  put_word(at + 4 + size, sum);
}
static int read_room(uint32_t at, uint32_t mark, uint8_t *what, uint32_t size) {
  uint32_t sum = 0;
  for (uint32_t i = 0; i < size; i++) sum += what[i] = (uint8_t)byte(at + 4 + i);
  return word(at) == mark && word(at + 4 + size) == sum;
}

// The flags that the story of Part 1 leaves set. Any other would start something of it again.
static const uint16_t happened[] = {111, 115, 120, 125, 127, 129, 130, 138, 140, 150, 151, 153, 154, 155, 157, 160, 161, 162, 165, 171, 181, 185, 211, 213, 215, 216, 218, 219, 220,
  225, 226, 227, 230, 231, 250, 251, 252, 253, 254, 255, 256, 257, 265, 270, 271, 272, 280, 281, 282, 285, 286, 288, 290, 295, 296, 460, 462};

static void finish_story(void) {
  memset(planet, 0, FLAGS_1 - STORY + FLAGS_1_BYTES);
  for (size_t i = 0; i < sizeof happened / sizeof *happened; i++) {  // Words of 32 flags, the first in the lowest bit.
    uint32_t flag = happened[i];
    planet[FLAGS_1 - STORY + flag / 32 * 4 + 3 - flag % 32 / 8] |= (uint8_t)(1u << flag % 8);
  }
}

static uint32_t tale(void) { return g_lbl_802A967C; }

static uint32_t change_mode(uint32_t to, uint32_t from, uint32_t mode) {
  moving = STAYS;
  if (to == PART_1 && from == PART_2) moving = GOES;
  if (to == PART_2 && from == PART_1 && visiting) moving = COMES_BACK;
  return moving == STAYS ? mode : 1;
}

// The saved game of Part 1 that has gone furthest, by its flags, for how the planet is. 0 if there's none.
static uint32_t part_1_slot(uint32_t context) {
  uint32_t best = 0;
  int most = 0;
  for (uint32_t i = 0; i < SAVED_SLOTS; i++) {
    uint32_t slot = word(context + SLOTS_AT + 8 * i);
    if (!slot || byte(slot) != USED || byte(context + TALE_OF_SLOT + i) != PART_1 || word(slot + MOON_ROOM) == MOON_MARK) continue;
    int flags = 0;
    for (uint32_t n = 0; n < FLAGS_1_BYTES; n++) for (uint32_t bits = byte(slot + FLAGS_1 + n); bits; bits &= bits - 1) flags++;
    if (flags > most) most = flags, best = slot;
  }
  return best;
}

static void save(uint32_t slot) {
  write_room(slot + ROOM, ROOM_MARK, planet, sizeof planet, planet_known);
  write_room(slot + MOON_ROOM, MOON_MARK, moon, sizeof moon, visiting);
}

static void change_slot(uint32_t context) {
  if (moving == STAYS) return;
  uint32_t slot = word(context + SLOTS_AT + 8 * CHANGE_SLOT);
  if (!slot || byte(slot) != USED) { log_line("planet: no slot for the change"); moving = STAYS; return; }
  if (moving == GOES) {
    static const uint8_t falcon[SHIP_BYTES] = {0, 1, 0, 107, 145}, whale[SHIP_BYTES] = {0, 1, 0, 110, 146};  // Beside Baron.
    for (uint32_t i = 0; i < sizeof moon; i++) moon[i] = (uint8_t)byte(slot + STORY + i);
    uint32_t from = planet_known ? 0 : part_1_slot(context);  // The first time, the chests are those of a saved game of Part 1.
    if (!planet_known) for (uint32_t i = 0; i < sizeof planet; i++) planet[i] = from ? (uint8_t)byte(from + STORY + i) : 0;
    const char *as = planet_known ? "as it was left" : from ? "with the chests of a saved game of Part 1" : "without a saved game of Part 1";
    finish_story(), planet_known = 1;
    for (uint32_t i = 0; i < sizeof planet; i++) put_byte(slot + STORY + i, planet[i]);
    for (uint32_t i = 0; i < SHIP_BYTES; i++) put_byte(slot + SHIPS + FALCON * SHIP_BYTES + i, falcon[i]), put_byte(slot + SHIPS + LUNAR_WHALE * SHIP_BYTES + i, whale[i]);
    visiting = 1, landing = 0;
    log_line("planet: to the Blue Planet, %s", as);
  } else {
    for (uint32_t i = 0; i < sizeof planet; i++) planet[i] = (uint8_t)byte(slot + STORY + i);
    for (uint32_t i = 0; i < sizeof moon; i++) put_byte(slot + STORY + i, moon[i]);
    visiting = 0, landing = 1;
    log_line("planet: back to the moon");
  }
  save(slot);
  uint32_t sum = 0;
  for (uint32_t i = 1; i <= SUM_BYTES; i++) sum += byte(slot + i);
  put_byte(slot + SUM_AT, (uint8_t)sum);
}

// Part 1 stops nearly everyone at level 50, and reading a game takes off the experience over that: here no one loses any.
static void load(uint32_t context, uint32_t slot) {
  planet_known = read_room(slot + ROOM, ROOM_MARK, planet, sizeof planet);
  visiting = read_room(slot + MOON_ROOM, MOON_MARK, moon, sizeof moon);
  landing = moving == COMES_BACK;
  if (visiting) {
    for (uint32_t i = 0; i < CHARACTERS; i++) {
      if (i != FUSOYA && i != GOLBEZ_THEN) put_word(context + RECORDS + i * RECORD_BYTES + MOST_LEVEL, TOP);
    }
  }
  moving = STAYS;
}

// The tale changes (r26, from r25) with all of the game (r7 = 1) or not; the slot it goes in was filled; one was read; one is filled; all is set back.
int hook_tale_mode(Regs *g) { return g->r[7] = change_mode(g->r[26], g->r[25], g->r[7]), 0; }
int hook_tale_slot(Regs *g) { return change_slot(g->r[19]), 0; }
int hook_slot_read(Regs *g) { return load(word(g->r[3]), g->r[4]), 0; }
int hook_slot_filled(Regs *g) { return save(g->r[30]), 0; }
int hook_new_game(Regs *g) {
  (void)g;
  if (moving == STAYS) visiting = landing = planet_known = 0;
  return 0;
}

// The Lunar Whale is in the ships of every tale, and leads to map 13, which Part 1 doesn't have: here it's the one that goes to the moon.
int hook_ship(Regs *g) {
  if (visiting && word(g->r[28] + SHIP) == LUNAR_WHALE) g->r[0] = TO_MOON;
  return 0;
}

// The maps. The game begins a tale on its map 0, whose first event goes on from there. The new ones are like it: a tile by two, all
// dark, with what to do in the event under the party. A line of an event: its number, the size of the rest and the rest.
enum { WHALE_BYTES = 8462, HEAD = 0x36, WIDTH = 0x25, HEIGHT = 0x26, MAP_FLAGS = 0x34, EVENTS = 0x35, EVENT_BYTES = 0x24, LINES_AT = 0x22 };
enum { CRYSTAL_X = 7, CRYSTAL_Y = 9, CRYSTAL = 0x1c, PICTURE = 0x13, PERSON_FLAGS = 0x1a, TALKS = 8, NEW_TEXT = 1899 };
static const uint32_t whale_print = 0x35df1086u, start_1_print = 0x460e9c39u, start_2_print = 0x98d042b4u;
static const uint8_t small_head[HEAD] = {[0x22] = 0xff, [WIDTH] = 1, [HEIGHT] = 2, [0x29] = 0xff, 0xff, [MAP_FLAGS] = 1, [EVENTS] = 2};
enum { SMALL_TILES = 4, SMALL_BEFORE = HEAD + SMALL_TILES + 1 };  // Tiles, walls and no battles.
static const uint8_t dark_event[EVENT_BYTES] = {0, 0, 1, 1, 1, 5, [LINES_AT + 1] = 2}, dark_lines[] = {0x56, 0, 0x2a, 6, 0, 0, 0, 0, 0, 1};
static const uint8_t to_world[] = {0x56, 0, 0x41, 6, 0, 1, 0, 107, 146, 0, 0x57, 0};
static const uint8_t to_moon[] = {0x56, 0, 0x61, 2, PART_2, 0, 0x57, 0};
static const uint8_t to_landing[] = {0x56, 0, 0x5e, 5, 0, 99, 0, 0x16, 0x1b, 0x41, 6, 0, 13, 0, 3, 12, 2, 0x57, 0};  // Where one comes aboard.

typedef struct { uint32_t to, used; } Out;
static void put(Out *out, const uint8_t *what, uint32_t size) {  // With to at 0 it only counts.
  if (out->to) for (uint32_t i = 0; i < size; i++) put_byte(out->to + out->used + i, what[i]);
  out->used += size;
}
static void copy(Out *out, uint32_t from, uint32_t size) {
  if (out->to) for (uint32_t i = 0; i < size; i++) put_byte(out->to + out->used + i, (uint8_t)byte(from + i));
  out->used += size;
}
static uint32_t half(uint32_t at) { return byte(at) << 8 | byte(at + 1); }

static uint32_t small_map(uint32_t to, const uint8_t *lines, uint32_t size) {
  uint8_t before[SMALL_BEFORE] = {0}, event[EVENT_BYTES] = {1, 0, 0, 1, 1, 1};
  Out out = {to, 0};
  memcpy(before, small_head, HEAD);
  for (uint32_t at = 0; at < size; at += 2u + lines[at + 1]) event[LINES_AT + 1]++;
  put(&out, before, sizeof before), put(&out, dark_event, sizeof dark_event), put(&out, dark_lines, sizeof dark_lines);
  put(&out, event, sizeof event), put(&out, lines, size);
  return out.used;
}

// Where the events of a map start.
static uint32_t events_at(uint32_t map) {
  uint32_t tiles = byte(map + WIDTH) * byte(map + HEIGHT), flags = byte(map + MAP_FLAGS), layers = (flags & 1) + (flags >> 1 & 1);
  if (byte(map + 0x22) != 0xff) layers = (flags & 3) == 3 ? 3 : 2;
  uint32_t at = HEAD + tiles * (layers + 1 + (flags >> 3 & 1));
  return at + 1 + 4 * byte(map + at);
}

// The big Crystal of the Lunar Whale, which only is there to be seen, answers when spoken to.
static uint32_t whale_map(uint32_t to, uint32_t map, uint32_t bytes) {
  static const uint8_t lines[] = {0x56, 0, 0x3b, 6, 0, 5, 0, 2, NEW_TEXT >> 8, NEW_TEXT & 0xff, 0x56, 0, 0x31, 0, 0x57, 0,  // Yes: line 5. No: line 2.
                                  0x56, 0, 0x31, 0, 0x36, 1, 0x0c, 0x2a, 6, 0, 0, 0xff, 0xff, 0xff, 6, 0x61, 2, PART_1, 0, 0x2a, 6, 1, 0, 0xff, 0xff, 0xff, 6, 0x57, 0};
  enum { LINES = 12 };
  uint32_t at = events_at(map);  // It's the first event, with no lines.
  if (byte(map + at + 1) != CRYSTAL_X || byte(map + at + 2) != CRYSTAL_Y || byte(map + at + PICTURE) != CRYSTAL || half(map + at + LINES_AT)) return 0;
  Out out = {to, 0};
  copy(&out, map, at + EVENT_BYTES), put(&out, lines, sizeof lines), copy(&out, map + at + EVENT_BYTES, bytes - at - EVENT_BYTES);
  if (to) put_byte(to + at + PERSON_FLAGS, (uint8_t)(byte(to + at + PERSON_FLAGS) | TALKS)), put_byte(to + at + LINES_AT + 1, LINES);
  return out.used;
}

// A line of the story: who is in the party or what they carry changes, a battle, the next tale, or a map that only has scenes.
static int of_story(uint32_t line) {
  static const uint16_t scenes[] = {5, 6, 7, 8, 9, 550, 551, 1500, 1501, 1750, 1850, 2550};
  switch (byte(line)) {
  case 0x0a: case 0x0b: case 0x0c: case 0x0d: case 0x0e: case 0x17: case 0x50: case 0x5b: case 0x61: return 1;
  case 0x41: for (size_t i = 0; i < sizeof scenes / sizeof *scenes; i++) if (half(line + 2) == scenes[i]) return 1;
  }
  return 0;
}

// A map of the planet without the events of the story: they wait for a flag that nothing sets. 0 if it has none.
static uint32_t quiet_map(uint32_t to, uint32_t map, uint32_t bytes) {
  static const uint8_t never[] = {1, 1, 511 >> 8, 511 & 0xff, 0x81};  // A condition: a flag, its number, and bank 1, set.
  uint32_t at = events_at(map), found = 0;
  Out out = {to, 0};
  if (to) copy(&out, map, bytes);
  for (uint32_t e = byte(map + EVENTS); e && at + EVENT_BYTES <= bytes; e--) {
    uint32_t head = at, lines = half(map + at + LINES_AT), story = 0;
    for (at += EVENT_BYTES; lines && at + 2 <= bytes; lines--) story |= (uint32_t)of_story(map + at), at += 2 + byte(map + at + 1);
    if (story && to) for (uint32_t i = 0; i < sizeof never; i++) put_byte(to + head + 6 + i, never[i]);
    found |= story;
  }
  return found ? bytes : 0;
}

uint32_t planet_test;  // Only for the tests: The Crystals begin with the Lunar Whale of Part 2.
static const uint8_t to_part_2[] = {0x56, 0, 0x61, 2, PART_2, 0, 0x57, 0}, aboard[] = {0x56, 0, 0x41, 6, 0, 13, 0, 7, 11, 0, 0x57, 0};

static uint32_t made(uint32_t to, uint32_t map, uint32_t bytes, uint32_t print) {
  if (planet_test && !visiting && !landing) {
    if (print == start_1_print) return small_map(to, to_part_2, sizeof to_part_2);
    if (print == start_2_print) return small_map(to, aboard, sizeof aboard);
  }
  if (tale() == PART_1 && visiting) {
    if (print == start_1_print) return small_map(to, to_world, sizeof to_world);
    if (print == 0x9fada5a7u || print == 0xdda7d617u) return small_map(to, to_moon, sizeof to_moon);  // 550 and 551: the end of Part 1.
    return quiet_map(to, map, bytes);
  }
  if (tale() != PART_2) return 0;
  if (landing && print == start_2_print) return small_map(to, to_landing, sizeof to_landing);
  landing = 0;
  return bytes == WHALE_BYTES && print == whale_print && has_text && choice(BLUE_PLANET) ? whale_map(to, map, bytes) : 0;
}

uint32_t planet_map_bytes(uint32_t map, uint32_t bytes, uint32_t print) { return made(0, map, bytes, print); }
int planet_map_write(uint32_t to, uint32_t map, uint32_t bytes, uint32_t print) {
  uint32_t size = made(to, map, bytes, print);
  if (size) log_line("planet: a map of tale %u made again, %u bytes", tale(), size);
  return size != 0;
}

// The question, in Japanese, English and French; the other languages have theirs from the English.
uint8_t *planet_file(const char *name, const uint8_t *from, uint32_t *size) {
  static const uint16_t japanese[] = {0x9752, 0x304d, 0x661f, 0x3078, 0x884c, 0x304d, 0x307e, 0x3059, 0x304b, 0xff1f, 0},
                        english[] = u"Travel to the Blue Planet?", french[] = u"Aller sur la Plan\u00e8te Bleue ?";
  static const uint16_t *const question[] = {japanese, english, french};
  enum { LANGUAGES = 3 };
  uint32_t at = 0, more = 0;
  if (strcmp(name, "fld/message.dat")) return 0;
  has_text = 0;
  if (!choice(BLUE_PLANET)) return 0;
  for (int i = 0; i < NEW_TEXT * LANGUAGES; i++) {
    if (at + 2 > *size) return 0;
    at += 2 + (uint32_t)(from[at] << 8 | from[at + 1]);
  }
  if (at + 2 * LANGUAGES > *size) return 0;
  for (int i = 0; i < 2 * LANGUAGES; i++) if (from[at + i]) return 0;  // Not empty: another tale's.
  for (int i = 0; i < LANGUAGES; i++) for (const uint16_t *c = question[i]; *c; c++) more += 2;
  uint8_t *to = malloc(*size + more), *out;
  if (!to) return 0;
  memcpy(to, from, at), out = to + at;
  for (int i = 0; i < LANGUAGES; i++) {
    uint32_t bytes = 0;
    while (question[i][bytes / 2]) bytes += 2;
    *out++ = (uint8_t)(bytes >> 8), *out++ = (uint8_t)bytes;
    for (const uint16_t *c = question[i]; *c; c++) *out++ = (uint8_t)(*c >> 8), *out++ = (uint8_t)*c;
  }
  memcpy(out, from + at + 2 * LANGUAGES, *size - at - 2 * LANGUAGES);
  *size += more;
  return has_text = 1, to;
}
