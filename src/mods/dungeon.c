// A Challenge Dungeon for The Crystals Part 3, which has none. Its data still has eight maps the makers tried things on, that
// no one can go to: tools/crystals_dungeon.py of ff4tay-recomp puts them right, joins them and adds the way in, on B29 of the
// Depths. Here are only its changes, so the maps are made from the player's own. It has three parts, each with
// its own party, and a guardian closes the way on three floors. At its end there are two battles, drawn from a few, with a hint. Their enemies are the game's; the formations and the
// texts are added here. Three sellers, in places drawn as the party comes in, have something rare.
// Adapted from ff4tay-recomp's crystals_dungeon.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
#include "mods/dungeon.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "mods/choices.h"
#include "mods/regs.h"

typedef struct { uint32_t bytes, print, new_bytes; int flat, number, change_bytes; const uint8_t *changes; } NewMap;
enum { MOST_ENEMIES = 2 };
#include "mods/dungeon_maps.h"

enum { HEAD = 0x36, WIDTH = 0x25, HEIGHT = 0x26 };

// The maps need the texts, which the game reads as a tale opens. So the choice counts as it was then: the dungeon can't open without them,
// nor close with a party in it. The formations are read for each battle.
static int has_texts;

static const NewMap *new_map(uint32_t map, uint32_t bytes) {
  if (!has_texts) return 0;
  for (size_t i = 0; i < sizeof new_maps / sizeof *new_maps; i++) {
    if (new_maps[i].bytes != bytes) continue;
    uint32_t print = 2166136261u;
    for (uint32_t n = 0; n < bytes; n++) print = (print ^ byte(map + n)) * 16777619u;
    if (print == new_maps[i].print) return &new_maps[i];
  }
  return 0;
}

uint32_t dungeon_map_bytes(uint32_t map, uint32_t bytes) {
  const NewMap *found = new_map(map, bytes);
  return found ? found->new_bytes : 0;
}

// The changes: how many bytes to copy, how many to leave out, how many new ones and those. Flat: the first layer of tiles, every
// other byte after the head, isn't there for them.
int dungeon_map_write(uint32_t to, uint32_t map, uint32_t bytes) {
  const NewMap *found = new_map(map, bytes);
  if (!found) return 0;
  uint32_t tiles = found->flat ? byte(map + WIDTH) * byte(map + HEIGHT) : 0, at = 0, out = 0;
  for (const uint8_t *change = found->changes, *end = change + found->change_bytes; change < end;) {
    uint32_t copy = (uint32_t)(change[0] << 8 | change[1]), skip = (uint32_t)(change[2] << 8 | change[3]), fresh = (uint32_t)(change[4] << 8 | change[5]);
    for (uint32_t i = 0; i < copy; i++, at++, out++) {
      uint32_t from = at < HEAD ? at : at < HEAD + tiles ? HEAD + 2 * (at - HEAD) + 1 : at + tiles;
      put_byte(to + out, (uint8_t)byte(map + from));
    }
    at += skip, change += 6;
    for (uint32_t i = 0; i < fresh; i++) put_byte(to + out++, *change++);
  }
  log_line("dungeon: map %d, %u bytes", found->number, (unsigned)out);
  return 1;
}

// fld/message.dat: for each text its Japanese, English and French, a count of bytes and UTF-16. These are some of the empty ones.
enum { FIRST_TEXT = 1900, LANGUAGES = 3, TEXT_COUNT = sizeof texts / sizeof *texts };

static uint8_t *add_texts(const uint8_t *from, uint32_t *size) {
  uint32_t at = 0, start = 0, more = 0, out;
  for (int i = 0; i < (FIRST_TEXT + TEXT_COUNT) * LANGUAGES; i++) {
    if (i == FIRST_TEXT * LANGUAGES) start = at;
    if (at + 2 > *size) return 0;
    uint32_t bytes = (uint32_t)(from[at] << 8 | from[at + 1]);
    if (i >= FIRST_TEXT * LANGUAGES && bytes) return 0;  // Not empty: another tale's.
    at += 2 + bytes;
    if (at > *size) return 0;
  }
  for (int i = 0; i < TEXT_COUNT; i++) more += LANGUAGES * (2 + 2 * (uint32_t)strlen(texts[i]));
  uint8_t *to = malloc(start + more + *size - at);
  if (!to) return 0;
  memcpy(to, from, start);
  out = start;
  for (int i = 0; i < TEXT_COUNT * LANGUAGES; i++) {
    const char *text = texts[i / LANGUAGES];
    uint32_t bytes = 2 * (uint32_t)strlen(text);
    to[out++] = (uint8_t)(bytes >> 8), to[out++] = (uint8_t)bytes;
    for (; *text; text++) to[out++] = 0, to[out++] = (uint8_t)*text;
  }
  memcpy(to + out, from + at, *size - at);
  *size = out + *size - at;
  return to;
}

// btl/form.bin: where each of 1024 formations is (little-endian, 0 = none). A formation: how many enemies, 7 bytes for each (number,
// x, y, and a byte) and how many of the party stand somewhere else, none here.
enum { FORMATIONS = 1024, FIRST_FORMATION = 910, ENEMY_BYTES = 7, NEW_FORMATIONS = sizeof formations / sizeof *formations };

static uint8_t *add_formations(const uint8_t *from, uint32_t *size) {
  if (*size < 2 * FORMATIONS || *size > 0xff00) return 0;
  uint8_t *to = malloc(*size + NEW_FORMATIONS * (2 + MOST_ENEMIES * ENEMY_BYTES));
  if (!to) return 0;
  memcpy(to, from, *size);
  for (int i = 0; i < NEW_FORMATIONS; i++) {
    uint8_t *place = to + 2 * (FIRST_FORMATION + i);
    if (place[0] || place[1]) { free(to); return 0; }
    place[0] = (uint8_t)*size, place[1] = (uint8_t)(*size >> 8);
    to[(*size)++] = (uint8_t)formations[i].count;
    for (int e = 0; e < formations[i].count; e++) {
      for (int n = 0; n < 3; n++) to[(*size)++] = (uint8_t)formations[i].enemies[e][n], to[(*size)++] = (uint8_t)(formations[i].enemies[e][n] >> 8);
      to[(*size)++] = 0;
    }
    to[(*size)++] = 0;
  }
  return to;
}

uint8_t *dungeon_file(const char *name, const uint8_t *from, uint32_t *size) {
  int is_texts = !strcmp(name, "fld/message.dat"), is_formations = !strcmp(name, "btl/form.bin");
  if (!is_texts && !is_formations) return 0;
  if (is_texts) has_texts = choice(NEW_DUNGEON);
  uint8_t *made = !has_texts ? 0 : is_texts ? add_texts(from, size) : add_formations(from, size);
  if (is_texts) has_texts = made != 0;
  if (made) log_line("dungeon: %s, %u bytes", name, (unsigned)*size);
  return made;
}

// Each of the three parts begins with the party setup, and whoever was in the party of one can't be in those of the next. Who can join the
// party is a bit for each in the game's context, and the setup only lists those with theirs. Once a party is chosen no one else keeps it, so
// that Minus can't change it. On the way out they're all given back, and the party is the one that came in.
// No game is saved meanwhile. A flag of the game says the party is inside: it isn't in any saved game, so it's gone if one is loaded.
// The events have lines that set the party (0x17), with a mark and a step: here they're given the numbers of who it is.
enum { CAN_JOIN = 0x1b3c8, JOIN_BYTES = 5, PARTY = 0x1b2ec, PARTY_BYTES = 0x30, PARTY_SIZE = 5, ROWS = 0x1b2d4, RECORDS = 0x1844, RECORD_BYTES = 0x26c, JOB = 0x20, FLAGS = 0x6c994 + 0x64, INSIDE = 0x1f1 };
enum { SETS_PARTY = 0x17, PARTY_MARK = 0x7a, NOBODY = 0xff, ENTER = 0, CHOSEN = 1, REST = 2, NEXT = 3, LEAVE = 4 };

static int can_join(uint32_t context, uint32_t who) { return byte(context + CAN_JOIN + who / 8) >> who % 8 & 1; }

static int entered;
static uint8_t could_join[JOIN_BYTES], came[PARTY_SIZE], rested[JOIN_BYTES];  // As they came in, and who can't be chosen again.
static char resting[2 * 48 + 2];  // Their names, in two lines.

static const char *const who_names[JOIN_BYTES * 8] = {"Cecil", "Kain", "Rosa", "Rydia", "Cid", "Edward", "Yang", "Palom", "Porom", "Edge", "Fusoya",
  "Golbez", "Ceodore", "Ursula", "Luca", "Leonora", "Harley", "Kain", "Gekkou", "Izayoi", "Zangetsu", "Tsukinowa", "Biggs", "Wedge", "Calca", "Brina",
  "Kain", "Elder", "Monk", "Monk", "Golbez", "Kain", "Black Mage", "White Mage", "Palom", "Porom", "Monk", "Cecil", "Kain", "Soldier"};

static int inside(uint32_t context) { return entered && word(context + FLAGS + INSIDE / 32 * 4) >> INSIDE % 32 & 1; }

// Those of the party have done their part.
static void party_rests(const uint8_t *party) {
  int count = 0, named = 0;
  for (int i = 0; i < PARTY_SIZE; i++) count += party[i] < JOIN_BYTES * 8;
  int in_line = count > 3 ? (count + 1) / 2 : count;
  resting[0] = 0;
  for (int i = 0; i < PARTY_SIZE; i++) {
    if (party[i] >= JOIN_BYTES * 8) continue;
    rested[party[i] / 8] |= (uint8_t)(1u << party[i] % 8);
    size_t used = strlen(resting);
    named++;
    snprintf(resting + used, sizeof resting - used, "%s%s", who_names[party[i]], named == count ? "" : named == in_line ? ",\n" : ", ");
  }
}

// The first who can still be chosen, for the party setup to begin with. If no one is left, everyone can again.
static void next_party(uint32_t context, uint8_t *party) {
  uint8_t next[PARTY_SIZE];
  int count = 0;
  memset(next, NOBODY, sizeof next);
  for (uint32_t i = 0; i < JOIN_BYTES; i++) put_byte(context + CAN_JOIN + i, (uint8_t)(could_join[i] & ~rested[i]));
  for (uint32_t who = 0; who < JOIN_BYTES * 8 && count < PARTY_SIZE; who++) {  // Job 0 says someone isn't there.
    if (can_join(context, who) && word(context + RECORDS + who * RECORD_BYTES + JOB)) next[count++] = (uint8_t)who;
  }
  if (count) { memcpy(party, next, sizeof next); return; }
  memset(rested, 0, sizeof rested);
  for (uint32_t i = 0; i < JOIN_BYTES; i++) put_byte(context + CAN_JOIN + i, could_join[i]);
}

// The game can't be saved, as it would be without those who are missing.
int hook_dungeon_saves(Regs *g) { return inside(word(g->r[31])) ? g->r[3] = 0, 1 : 0; }

// The text with the names is a row of asterisks in the game's memory, as long as the longest there can be.
static void fill_names(uint32_t number, uint32_t text) {
  static int names;
  if (!names) for (names = FIRST_TEXT; names < FIRST_TEXT + TEXT_COUNT && texts[names - FIRST_TEXT][0] != '*'; names++) {}
  if (number != (uint32_t)names || !text || !resting[0]) return;
  for (uint32_t i = 0; i <= strlen(resting); i++) put_byte(text + i, (uint8_t)resting[i]);
}

static void set_party(uint32_t context, uint32_t line) {  // Line: where its number is, and the six bytes after it.
  if (byte(line) != SETS_PARTY || byte(line + 1) != PARTY_MARK) return;
  uint32_t step = byte(line + 2);
  uint8_t party[PARTY_SIZE];
  for (uint32_t i = 0; i < PARTY_SIZE; i++) party[i] = (uint8_t)word(context + PARTY + i * PARTY_BYTES);  // Nobody is -1.
  if (step == ENTER) {
    for (uint32_t i = 0; i < JOIN_BYTES; i++) could_join[i] = (uint8_t)byte(context + CAN_JOIN + i);
    memcpy(came, party, sizeof came);
    memset(rested, 0, sizeof rested);
    entered = 1;
  } else if (inside(context)) {  // Not so in a game saved in there.
    if (step == CHOSEN) {
      uint8_t bits[JOIN_BYTES] = {0};
      for (int i = 0; i < PARTY_SIZE; i++) if (party[i] < JOIN_BYTES * 8) bits[party[i] / 8] |= (uint8_t)(1u << party[i] % 8);
      for (uint32_t i = 0; i < JOIN_BYTES; i++) put_byte(context + CAN_JOIN + i, bits[i] & could_join[i]);
    } else if (step == REST) {
      party_rests(party);
    } else if (step == NEXT) {
      next_party(context, party);
    } else if (step == LEAVE) {
      for (uint32_t i = 0; i < JOIN_BYTES; i++) put_byte(context + CAN_JOIN + i, could_join[i]);
      memcpy(party, came, sizeof party);
      entered = 0;
    }
  }
  for (uint32_t i = 0; i < PARTY_SIZE; i++) put_byte(line + 1 + i, party[i]);
  put_byte(line + 1 + PARTY_SIZE, (uint8_t)word(context + ROWS));  // As it is.
  log_line("dungeon: step %u, party %d %d %d %d %d", (unsigned)step, party[0], party[1], party[2], party[3], party[4]);
}

// A line of an event is done (r25: where it is).
int hook_dungeon_party(Regs *g) { return set_party(word(g->r[24]), g->r[25]), 0; }

// A text is looked up by its number (r4), and found (r3).
static uint32_t wanted;
int hook_dungeon_text(Regs *g) { return wanted = g->r[4], 0; }
int hook_dungeon_text_found(Regs *g) { return fill_names(wanted, g->r[3]), 0; }
