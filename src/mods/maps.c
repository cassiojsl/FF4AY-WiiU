// Maps as they are loaded: the door to Ceodore's Challenge Dungeon, people who open the party setup, music for the silent ones.
// Adapted from ff4tay-recomp's mods.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later). Every map to be changed is known by
// the print of all its bytes, so any other is left alone.
#include "mods/maps.h"

#include <stddef.h>

#include "log.h"
#include "mods/choices.h"
#include "mods/dungeon.h"
#include "mods/planet.h"
#include "mods/regs.h"

enum { NOBODY = 0xffffffff };
static int talk_map;  // Whether someone on this map opens the party setup: NO_TALK, ON_FALCON or AT_CHALLENGE.
int maps_talk(void) { return talk_map; }

// Ceodore's Challenge Dungeon. His tale has all of it (maps 109-115) and the room of Challengingway before it (3707),
// whose way out leads to the tile 16,30 of Mist Cave B1 (3700), but the cave has no door to the room. This puts it there,
// a tile above, like the cave's other doors. Challengingway only speaks if flag 0x17 is set, which the tale does elsewhere
// (map 3602): he does anyway now, and no flag is written. Both maps are known by their bytes, so no other is touched.
// A map: 0x36 bytes of header (+0x25 width, +0x26 height, +0x35 events), two layers of tiles together, a byte of wall for each tile, events.
enum { MIST_CAVE_BYTES = 6715, ROOM_BYTES = 779, MAP_EVENTS = 0x35, MAP_TILES = 0x36, CAVE_SIDE = 32, EVENT_BYTES = 0x24,
       DOOR_X = 16, DOOR_Y = 29, DOOR_TILE = 0x78, WALL_TILE = 0x37, TILES_READ = 2 };
// A door (kind 4) as that of 3701 to 3706, with another id and place: to the map 3707, tile 4,11, looking up.
static const uint8_t door[EVENT_BYTES] = {0x14, DOOR_X, DOOR_Y, 1, 1, 4, [0x16] = 3707 >> 8, 3707 & 0xff, 0, 4, 11, 1, 0, 0, 0x79, 0x30};
static const uint8_t if_flag[] = {0x3d, 6, 1, 0, 4, 0, 0x17, 0x81}, always[] = {0x3f, 2, 0, 4};  // Go to line 4 of what he says.

static uint32_t map_print(uint32_t map, uint32_t bytes) {
  uint32_t print = 2166136261u;
  for (uint32_t i = 0; i < bytes; i++) print = (print ^ byte(map + i)) * 16777619u;
  return print;
}

// People who open the party setup once they've spoken, as the crew of the Lunar Whale do in Part 2 of The Crystals: the lines
// added to what they say list who can join, go dark, open the screen and come back. Each map is known by its bytes.
// On the Falcon, in Part 1, its crew wait on the deck (1502) and in the cabin (1550), and the lines go at the end.
// In each tale, Challengingway offers the Challenge Dungeon: they go where the answer is yes, before he sends the party there.
// A line of an event is its number, the size of the rest and the rest. Those that go to another line are fixed.
enum { MAP_SHEET_2 = 0x22, MAP_WIDTH = 0x25, MAP_HEIGHT = 0x26, MAP_FLAGS = 0x34, EVENT_LINES = 0x22 };
enum { LISTS = 0x14, JOINS = 0x15, CHOICE = 0x3b, IF = 0x3d, GO_TO = 0x3f, GO_TO_ANY = 0x40, END = 0x57 };
enum { HARLEY = 16, HARLEY_ABOARD = 0xe3, IF_FLAG = 1, IF_JOB = 8, IS_SET = 0x80, PARTY = 0x1b2ec, PARTY_BYTES = 0x30, PARTY_SIZE = 5 };
enum { MOST_LISTED = 10, MOST_SPEAKERS = 5, NO_MORE = 0xff, AT_END = -1, NOWHERE = -2 };
typedef struct {
  uint32_t bytes, print;
  uint8_t speakers[MOST_SPEAKERS + 1], listed[MOST_LISTED], if_there[MOST_LISTED];  // Ids, up to NO_MORE. If there: job 0 says someone isn't.
  int falcon;
} Talk;
#define FALCON_CREW {3, 14, 9, 30, NO_MORE}, {24, 25, 20, 19, 18, 21, NO_MORE}, 1
static const Talk talks[] = {
  {2966, 0xde69e256u, {4, 5, NO_MORE}, FALCON_CREW},
  {3022, 0xd20db19au, {6, 7, 8, 9, 0x10, NO_MORE}, FALCON_CREW},
  {779, 0xe1200f6du, {2, NO_MORE}, {12, 1, 32, 33, 0, 2, 4, 22, 23, NO_MORE}, {NO_MORE}, 0},  // Ceodore's: also the Hooded Man, the mages, Cecil, Rosa, Cid, Biggs, Wedge.
  {6935, 0x6bd53a1eu, {0x1e, NO_MORE}, {3, 14, NO_MORE}, {24, 25, NO_MORE}, 0},  // Rydia's: Luca, Calca, Brina.
  {1895, 0xa072f090u, {0x0c, NO_MORE}, {6, 13, 28, 29, 36, NO_MORE}, {NO_MORE}, 0},  // Yang's: Ursula and the three monks.
  {7128, 0x4d27c695u, {0x2c, NO_MORE}, {7, 15, NO_MORE}, {NO_MORE}, 0},  // Palom's: Leonora.
  {3597, 0x459ab371u, {0x15, NO_MORE}, {9, NO_MORE}, {18, 19, 20, 21, NO_MORE}, 0},  // Edge's: his four ninjas.
  {2094, 0x09cccbbcu, {0x15, NO_MORE}, {8, 7, 17, 32, 33, 27, 3, NO_MORE}, {NO_MORE}, 0},  // Porom's: Palom, Kain, the mages, the Elder, Rydia.
  {7837, 0xcf1cec9du, {0x32, NO_MORE}, {5, 16, 37, 38, 39, NO_MORE}, {NO_MORE}, 0},  // Edward's: Harley and the three guards.
  {3373, 0x94ef4db0u, {0x18, NO_MORE}, {12, 26, 2, 4, 5, 8, NO_MORE}, {NO_MORE}, 0},  // Kain's: Ceodore, Kain, Rosa, Cid, Edward, Porom. The mages have no spells or levels here.
  {2197, 0x58214f08u, {0x0f, NO_MORE}, {30, 10, NO_MORE}, {NO_MORE}, 0}};  // The Lunarians': Golbez and Fusoya.
static const uint8_t opens_setup[] = {0x32, 1, 5, 0x2a, 6, 0, 0, 0, 0, 0, 6, 0x16, 0, 0x2a, 6, 1, 0, 0, 0, 0, 6};
enum { OPENS_LINES = 4 };

static const Talk *talk_of(uint32_t map, uint32_t bytes) {
  for (size_t i = 0; i < sizeof talks / sizeof *talks; i++) {
    if (talks[i].bytes == bytes && choice(talks[i].falcon ? FALCON_PARTY : CHALLENGE_PARTY) && map_print(map, bytes) == talks[i].print) return &talks[i];
  }
  return 0;
}

static int has(const uint8_t *ids, uint32_t id) {
  for (; *ids != NO_MORE; ids++) if (*ids == id) return 1;
  return 0;
}

static void put(uint32_t to, uint32_t *out, const uint8_t *what, uint32_t size) {  // With to at 0 it only counts.
  if (to) for (uint32_t i = 0; i < size; i++) put_byte(to + *out + i, what[i]);
  *out += size;
}

static uint32_t put_setup(const Talk *talk, uint32_t to, uint32_t *out, uint32_t line) {  // Line: the number of the first. Returns how many.
  uint32_t first = line;
  uint8_t list[3 + MOST_LISTED] = {LISTS, 1};
  for (const uint8_t *id = talk->listed; *id != NO_MORE; id++) list[3 + list[2]++] = *id, list[1]++;
  put(to, out, list, 2u + list[1]), line++;
  for (const uint8_t *id = talk->if_there;; id++) {
    int harley = *id == NO_MORE;
    if (harley && !talk->falcon) break;
    const uint8_t who = harley ? HARLEY : *id, after = (uint8_t)(line + 2);
    const uint8_t lines[] = {IF, 6, harley ? IF_FLAG : IF_JOB, (uint8_t)((line + 2) >> 8), after, 0, harley ? HARLEY_ABOARD : who, (uint8_t)harley, JOINS, 2, who, 1};
    put(to, out, lines, sizeof lines), line += 2;
    if (harley) break;
  }
  put(to, out, opens_setup, sizeof opens_setup);
  return line + OPENS_LINES - first;
}

static uint32_t half(uint32_t at) { return byte(at) << 8 | byte(at + 1); }

// Copies the map with those lines, and returns its bytes. The door of Ceodore's Challenge Dungeon also needs its change here.
static uint32_t talk_change(const Talk *talk, uint32_t to, uint32_t map, uint32_t bytes) {
  uint32_t tiles = byte(map + MAP_WIDTH) * byte(map + MAP_HEIGHT), flags = byte(map + MAP_FLAGS), layers = (flags & 1) + (flags >> 1 & 1);
  if (byte(map + MAP_SHEET_2) != 0xff) layers = (flags & 3) == 3 ? 3 : 2;
  uint32_t from = MAP_TILES + tiles * (layers + 1 + (flags >> 3 & 1)), events = byte(map + MAP_EVENTS), out = 0, nothing = 0;
  uint32_t more = put_setup(talk, 0, &nothing, 0);
  int speaks = bytes == ROOM_BYTES && choice(CEODORE_DUNGEON);
  from += 1 + 4 * byte(map + from);
  if (to) for (uint32_t i = 0; i < from; i++) put_byte(to + i, byte(map + i));
  out = from;
  for (uint32_t e = 0; e < events && from + EVENT_BYTES <= bytes; e++) {
    uint32_t lines = half(map + from + EVENT_LINES), head = out, first = from + EVENT_BYTES, at = first, added = 0, last = 0;
    int speaker = has(talk->speakers, byte(map + from)), where = talk->falcon ? AT_END : NOWHERE;
    for (uint32_t line = 0; speaker && line < lines; line++) {
      if (where == NOWHERE && byte(map + at) == CHOICE) where = (int)half(map + at + 2);
      at += 2 + byte(map + at + 1);
    }
    at = first;
    if (to) for (uint32_t i = 0; i < EVENT_BYTES; i++) put_byte(to + out + i, byte(map + from + i));
    out += EVENT_BYTES;
    for (uint32_t line = 0; line < lines; line++) {
      uint32_t size = 2 + byte(map + at + 1);
      last = byte(map + at);
      if (speaker && (where == AT_END ? last == END : where == (int)line)) added += put_setup(talk, to, &out, line + added);
      uint32_t same = 0;
      while (same < sizeof if_flag && byte(map + at + same) == if_flag[same]) same++;
      if (speaker && speaks && same == sizeof if_flag) {
        put(to, &out, always, sizeof always);  // To a line before any added.
        at += size;
        continue;
      }
      if (to) for (uint32_t i = 0; i < size; i++) put_byte(to + out + i, byte(map + at + i));
      uint32_t goes = last == IF || last == GO_TO ? 1 : last == CHOICE ? 2 : last == GO_TO_ANY ? byte(map + at + 2) : 0;
      uint32_t place = last == IF || last == GO_TO_ANY ? 3 : 2;
      if (speaker && to) for (uint32_t g = 0; g < goes; g++, place += 2) {  // Each has moved by the lines added before it.
        uint32_t target = half(map + at + place), moved = target, look = first;
        for (uint32_t n = 0; n < target && n < lines; n++) {
          if (where == AT_END ? byte(map + look) == END : where == (int)n) moved += more;
          look += 2 + byte(map + look + 1);
        }
        put_byte(to + out + place, (uint8_t)(moved >> 8)), put_byte(to + out + place + 1, (uint8_t)moved);
      }
      out += size, at += size;
    }
    if (speaker && where == AT_END && last != END) added += put_setup(talk, to, &out, lines + added);
    if (to) put_byte(to + head + EVENT_LINES, (uint8_t)((lines + added) >> 8)), put_byte(to + head + EVENT_LINES + 1, (uint8_t)(lines + added));
    from = at;
  }
  if (to) for (uint32_t i = 0; from + i < bytes; i++) put_byte(to + out + i, byte(map + from + i));
  return out + bytes - from;
}

// Whoever is in the party isn't also seen on the Falcon. The game asks if a condition is met; those of the crew are that
// they have a job or, for Harley, a flag. Asked the other way round, as the lines added do to list them, it isn't touched.
static uint32_t condition(uint32_t map, uint32_t kind, uint32_t value, uint32_t wanted, uint32_t met) {
  if (talk_map != ON_FALCON) return met;
  int crew = kind == IF_JOB ? wanted != 0 : kind == IF_FLAG && value == HARLEY_ABOARD && (wanted & IS_SET);
  uint32_t who = kind == IF_JOB ? value & 0xff : HARLEY;
  for (uint32_t i = 0; crew && i < PARTY_SIZE; i++) if (word(word(map) + PARTY + i * PARTY_BYTES) == who) return 0;
  return met;
}

// Maps that start with no music (-1 in the byte at +0x29 of the header). The game leaves it to their events, but those that
// play it do so only for some flags (Damcyan in Edward's tale, for one), so many places are silent at times. Each map, known
// by a hash of all its bytes, gets as it starts the track of the first event of its own that runs by itself, or one that
// suits the place if it has none. Any event that plays or stops music still does it afterwards.
static const struct { uint32_t print; uint8_t track; } silent[] = {
  {0x1d8c3e8cu, 5},  // pro 0 (its script)
  {0x5a5f8665u, 29},  // pro 103 (place)
  {0x7095c219u, 30},  // pro 106 (place)
  {0x2e6da6a9u, 24},  // pro 107 (place)
  {0x34c22f8fu, 14},  // pro 108 (place)
  {0x83d7a5ceu, 18},  // pro 3602 (place)
  {0xe0255a0au, 34},  // ryd 12 (its script)
  {0xccd03085u, 23},  // ryd 5001 (its script)
  {0x9039634fu, 23},  // ryd 5004 (its script)
  {0x969afc1eu, 19},  // yan 1850 (place)
  {0x4dae36b1u, 11},  // yan 5105 (its script)
  {0x3c5d6083u, 51},  // pal 5400 (its script)
  {0xa995ab39u, 30},  // pal 5401 (place)
  {0xcd163ba8u, 24},  // edg 1100 (its script)
  {0x4fa8d2bdu, 12},  // edg 2407 (its script)
  {0x9ec4cf40u, 6},  // edg 6600 (its script)
  {0xb7d747e0u, 15},  // edg 700 (its script)
  {0x459ab371u, 15},  // edg 701 (its script)
  {0x2408ccecu, 15},  // edg 702 (its script)
  {0x08e5a681u, 15},  // edg 703 (its script)
  {0xdaa858f5u, 15},  // edg 704 (its script)
  {0x9218e24fu, 15},  // edg 705 (its script)
  {0x82f815c3u, 15},  // edg 707 (its script)
  {0x850d6229u, 15},  // edg 708 (its script)
  {0x0231cfc7u, 15},  // edg 709 (its script)
  {0x9d3c4e2au, 30},  // pol 3200 (its script)
  {0x90a0de88u, 11},  // gil 1403 (place)
  {0xae3d9628u, 15},  // gil 2500 (its script)
  {0x6cd7eaf7u, 15},  // gil 2501 (its script)
  {0xd4bddb7eu, 15},  // gil 2502 (its script)
  {0x3a430677u, 15},  // gil 2503 (its script)
  {0xe6207fcau, 15},  // gil 2504 (its script)
  {0xe3ad7658u, 15},  // gil 2505 (its script)
  {0xaadbc093u, 15},  // gil 2506 (its script)
  {0xd5209528u, 15},  // gil 2507 (its script)
  {0x5103bb53u, 15},  // gil 2508 (its script)
  {0xf1c76ab8u, 15},  // gil 2509 (its script)
  {0xc2a2ca5bu, 11},  // gil 3700 (place)
  {0xecd0fb3cu, 21},  // cai 100 (its script)
  {0xf5d3eb99u, 21},  // cai 101 (its script)
  {0x54ddcd93u, 29},  // cai 102 (place)
  {0x85e42f00u, 6},  // cai 151 (its script)
  {0xc8709d43u, 15},  // cai 2503 (its script)
  {0xfeb84cb3u, 18},  // cai 3800 (its script)
  {0xa200459bu, 18},  // cai 3806 (its script)
  {0x9f796a69u, 42},  // gol 4500 (its script)
  {0x3de1f1bau, 44},  // gol 8050 (its script)
  {0x0e2ab8ebu, 41},  // endB 100 (place)
  {0xc9accb51u, 40},  // endB 101 (place)
  {0x35df1086u, 40},  // endB 13 (its script)
  {0x34c87e04u, 41},  // endB 206 (place)
  {0xa45c547du, 42},  // endB 3900 (its script)
  {0xc7e5ebdfu, 41},  // endB 50 (place)
  {0x4fc2046du, 42},  // endB 504 (its script)
  {0x66362422u, 41},  // endB 8900 (its script)
  {0xb1ed549eu, 48},  // endB 8976 (its script)
  {0xc560bec6u, 41},  // endB 99 (place)
  {0xed71979cu, 24},  // endC 1105 (place)
  {0xff244d12u, 3},  // endC 1702 (place)
  {0x2e804b45u, 19},  // endC 1805 (place)
  {0x2a6d74aeu, 53},  // endC 202 (place)
  {0x3c94eb07u, 15},  // endC 2503 (place)
  {0x4504e807u, 3},  // endC 3102 (place)
  {0xb623dd5fu, 3},  // endC 3103 (place)
  {0x2b462d64u, 30},  // endC 3201 (place)
  {0xb729cee7u, 18},  // endC 3610 (place)
  {0xf70aff92u, 3},  // endC 3901 (place)
  {0x23842f2cu, 1},  // endC 504 (place)
  {0xd418b31du, 14},  // endC 703 (place)
  {0x458b4fdcu, 34},  // endC 902 (place)
  {0x22b9e8c3u, 43},  // endC 9160 (its script)
  {0xf7865989u, 43},  // endC 9170 (its script)
  {0xabc7b671u, 43},  // endC 9180 (its script)
  {0x384104a8u, 43},  // endC 9190 (its script)
  {0xa48be219u, 51},  // endC 9200 (its script)
  {0x73f3697eu, 43},  // endC 9250 (its script)
  {0xb3625584u, 43},  // endC 9300 (its script)
};
static uint32_t loading_print;  // Of the map being loaded, as it comes from its file.

static uint32_t change_bytes(uint32_t map, uint32_t bytes) {
  talk_map = NO_TALK, loading_print = 0;
  if (!map) return 0;
  loading_print = map_print(map, bytes);
  uint32_t dungeon = dungeon_map_bytes(map, bytes);
  if (dungeon) return dungeon;
  uint32_t planet = planet_map_bytes(map, bytes, loading_print);
  if (planet) return planet;
  const Talk *talk = talk_of(map, bytes);
  if (talk) { talk_map = talk->falcon ? ON_FALCON : AT_CHALLENGE; return talk_change(talk, 0, map, bytes); }
  if (!choice(CEODORE_DUNGEON)) return 0;
  if (bytes == MIST_CAVE_BYTES && map_print(map, bytes) == 0xfa2cbcf7u) return bytes + sizeof door;
  if (bytes == ROOM_BYTES && map_print(map, bytes) == 0xe1200f6du) return bytes - sizeof if_flag + sizeof always;
  return 0;
}

static void change_map(uint32_t to, uint32_t map, uint32_t bytes) {
  if (dungeon_map_write(to, map, bytes) || planet_map_write(to, map, bytes, loading_print)) return;
  const Talk *talk = talk_map ? talk_of(map, bytes) : 0;
  if (talk) {
    talk_change(talk, to, map, bytes);
    log_line("maps: %s: the party setup opens here", talk->falcon ? "falcon_party" : "challenge_party");
    return;
  }
  if (bytes == MIST_CAVE_BYTES) {
    uint32_t tile = DOOR_Y * CAVE_SIDE + DOOR_X, above = tile - CAVE_SIDE;
    for (uint32_t i = 0; i < bytes; i++) put_byte(to + i, byte(map + i));
    for (uint32_t i = 0; i < sizeof door; i++) put_byte(to + bytes + i, door[i]);
    put_byte(to + MAP_EVENTS, (uint8_t)(byte(map + MAP_EVENTS) + 1));
    put_byte(to + MAP_TILES + above * TILES_READ, 0), put_byte(to + MAP_TILES + above * TILES_READ + 1, WALL_TILE);  // Over who goes in.
    put_byte(to + MAP_TILES + tile * TILES_READ, DOOR_TILE);
    put_byte(to + MAP_TILES + CAVE_SIDE * CAVE_SIDE * TILES_READ + tile, 0);
    log_line("maps: ceodore_dungeon: door added to Mist Cave B1");
    return;
  }
  uint32_t from = 0;
  for (uint32_t i = 0; i < bytes && from < bytes;) {
    uint32_t same = 0;
    while (same < sizeof if_flag && i + same < bytes && byte(map + i + same) == if_flag[same]) same++;
    if (same == sizeof if_flag) {
      for (uint32_t n = 0; n < sizeof always; n++) put_byte(to + from++, always[n]);
      i += sizeof if_flag;
      log_line("maps: ceodore_dungeon: Challengingway speaks");
    } else put_byte(to + from++, byte(map + i++));
  }
}

// Edward and Porom in Kain's Tale, where Challengingway lists them: their record stops them at the level they start at, 30
// and 20, though the level table goes on, so here they can reach that of Rosa and Cid. And as the tale has no harps, Edward
// has a Dark Harp. The level isn't in the saved games, but the equipment is, so the harp is also given when one is loaded,
// unless there is already one: to his hand, or to the bag if he holds something or is in the party.
enum { TITLE = 0x1634, RECORDS = 0x1844, RECORD_BYTES = 0x26c, HANDS = 0x34, MOST_LEVEL = 0x248, BAG = 0x1b3d0 };
enum { CHARACTERS = 40, EDWARD = 5, POROM = 8, KAIN_LEVEL = 50, DARK_HARP = 423 };

static int in_kains_tale(uint32_t context) {
  static const uint8_t title[] = {0x83, 0x4a, 0x83, 0x43, 0x83, 0x93, 0x95, 0xd2, 0};  // As its start.dat has it.
  for (uint32_t i = 0; i < sizeof title; i++) if (byte(context + TITLE + i) != title[i]) return 0;
  return choice(CHALLENGE_PARTY);
}

void hook_characters_loaded(uint32_t context) {
  if (!in_kains_tale(context)) return;
  put_word(context + RECORDS + EDWARD * RECORD_BYTES + MOST_LEVEL, KAIN_LEVEL);
  put_word(context + RECORDS + POROM * RECORD_BYTES + MOST_LEVEL, KAIN_LEVEL);
  put_word(context + RECORDS + EDWARD * RECORD_BYTES + HANDS, DARK_HARP);
}

void hook_game_loaded(uint32_t loader) {
  uint32_t context = word(loader), hands = context + RECORDS + EDWARD * RECORD_BYTES + HANDS;
  if (!in_kains_tale(context)) return;
  int owned = word(context + BAG + 4 * DARK_HARP) != 0, free = !word(hands) && !word(hands + 4);
  for (uint32_t i = 0; i < CHARACTERS; i++) {
    uint32_t held = context + RECORDS + i * RECORD_BYTES + HANDS;
    if (word(held) == DARK_HARP || word(held + 4) == DARK_HARP) owned = 1;
  }
  for (uint32_t i = 0; i < PARTY_SIZE; i++) if (word(context + PARTY + i * PARTY_BYTES) == EDWARD) free = 0;
  if (owned) return;
  put_word(free ? hands : context + BAG + 4 * DARK_HARP, free ? DARK_HARP : 1);
  log_line("maps: challenge_party: a Dark Harp for Edward, %s", free ? "equipped" : "in the bag");
}

int hook_condition(Regs *g) { return g->r[30] = condition(g->r[28], g->r[25], g->r[29], g->r[31], g->r[30]), 0; }

// The music a map starts with, as the game read it from its header: -1 is none.
int hook_map_music(Regs *g) {
  if (g->r[0] != NOBODY) return 0;
  for (size_t i = 0; loading_print && choice(MAP_MUSIC) && i < sizeof silent / sizeof *silent; i++) {
    if (silent[i].print == loading_print) g->r[0] = silent[i].track;
  }
  log_line("maps: %08x has no music of its own: %d", (unsigned)loading_print, (int)g->r[0]);
  return 0;
}

typedef struct { uint32_t at, size; } Block;  // Of the game's memory, as it keeps them.
void g_fn_80011770(Block *made, uint32_t size);
void g_fn_800118B0(Block *freed);

// A map has come from its file: r3 and r4 are where it is and its size, in memory of its own.
int hook_map(Regs *g) {
  Block old = {g->r[3], g->r[4]}, block = {0, 0};
  uint32_t size = change_bytes(old.at, old.size);
  if (size) g_fn_80011770(&block, size);
  if (!block.at) return 0;
  change_map(block.at, old.at, old.size);
  g_fn_800118B0(&old);
  g->r[3] = block.at, g->r[4] = block.size;
  return 0;
}

uint32_t maps_print(void) { return loading_print; }
