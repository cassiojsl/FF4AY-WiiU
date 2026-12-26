// What each page says is from ff4tay-recomp's options_screen.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
#include "mods/catalog.h"

#include <stdio.h>
#include <string.h>

#include "log.h"
#include "mods/bands.h"
#include "mods/bestiary.h"
#include "mods/language.h"
#include "mods/words.h"
#include "mods/pictures.h"
#include "mods/regs.h"
#include "options.h"

enum { YELLOW = (int)0xffff80ff, FIRST = 62, PITCH = 28, SEEN = 10, FACT = 26, ABOUT = 372, MARGIN = 30, LINE = 24 };
enum { ENEMIES_AT = 0x1d5d8, ENEMY_COUNT = 0x1d5dc, ITEMS_AT = 0x1d5d4 };
typedef enum { CLOSED, TALES_PAGE, ENEMIES_PAGE, ENEMY_PAGE, BANDS_PAGE, BAND_PAGE, MUSIC_PAGE } Page;
static Page page;
static struct { int at, first; } places[MUSIC_PAGE + 1];
static int tale, enemy, music_before, music_changed;

extern uint32_t g_lbl_802A967C;  // The number of the tale the game reads its files for.
extern uint8_t *g_lbl_802A9610;  // Its letters,
extern int g_lbl_802A8D44;       // and how wide it draws them, in percent.

void hook_enemies_loaded(uint32_t game) { bestiary_loaded((int)g_lbl_802A967C, word(game + ENEMIES_AT), word(game + ENEMY_COUNT), word(game + ITEMS_AT)); }
int hook_beaten(Regs *g) { return bestiary_beaten(word(g->r[31] + 8)), 0; }
void catalog_frame(uint32_t game) { bestiary_frame(), bands_look(game); }

// --- The music ---
// The number the game asks for each track by. Left out: the numbers without one, and 48, which is a copy of the first.
static const struct { int number; const char *name; } tracks[] = {
  {0, "Prologue"}, {1, "Kingdom of Baron"}, {2, "Theme of Love"}, {3, "Town"}, {4, "Opening"}, {5, "Title"}, {6, "Main Theme"}, {7, "Battle 1"},
  {8, "Fanfare"}, {9, "Fat Chocobo"}, {10, "Chocobo"}, {11, "Dungeon"}, {12, "Battle 2"}, {13, "Bomb Ring"}, {14, "Rydia"}, {15, "Damcyan"},
  {16, "Sorrow"}, {17, "Edward's Lute"}, {18, "Mount Ordeals"}, {19, "Fabul"}, {20, "Run!"}, {21, "Suspicion"}, {22, "Golbez"}, {23, "Cid"},
  {24, "Mysidia"}, {25, "A Long Way to Go 1"}, {26, "A Long Way to Go 2"}, {27, "Palom and Porom"}, {28, "The Dreadful Fight"}, {29, "The Airship"},
  {30, "Troia"}, {31, "Samba"}, {32, "Tower of Babil"}, {33, "Somewhere in the World"}, {34, "Land of the Dwarves"}, {35, "Chocobo 2"},
  {36, "King Giott"}, {37, "Dancing Dolls"}, {39, "Land of Illusions"}, {40, "The Lunar Whale"}, {41, "The Moon"}, {42, "The Lunarians"},
  {43, "The Giant of Babil"}, {44, "The Final Battle"}, {51, "The Maenads"}, {52, "Battle with the Maenads"}, {53, "The Last Dungeon"},
  {54, "Last Boss 1"}, {55, "Last Boss 2"}, {56, "Last Boss 3"}, {57, "Last Boss 4"}, {58, "Ending 1"}, {59, "Ending 2"}, {60, "Ending 3"},
  {45, "Ending 4"}, {62, "Rydia (short)"}, {63, "Damcyan (short)"}, {64, "Sorrow (short)"}, {65, "Town (short)"}};
enum { TRACKS = sizeof tracks / sizeof *tracks, WANTED = 0xc, ON = 0x20, SILENCE = -1 };

static int *sounds(char *game, int at) { return (int *)(game + SOUND + at); }
static int track_on(char *game) {
  for (int i = 0; i < TRACKS; i++) if (tracks[i].number == *sounds(game, ON)) return i;
  return -1;
}
static void ask(char *game, int track) {
  if (!music_changed) music_before = *sounds(game, ON), music_changed = 1;
  *sounds(game, WANTED) = track;
  log_line("music: %d", track);
}

// --- Lists ---
static int count_of(void) {
  return page == TALES_PAGE ? TALES : page == ENEMIES_PAGE ? bestiary_rows() : page == BANDS_PAGE ? bands_rows() : page == MUSIC_PAGE ? TRACKS : 0;
}

static void go(Page to, int at) { page = to, places[to].at = at, places[to].first = 0; }

void catalog_open(Catalog which) {
  if (which == TALES_LIST) go(TALES_PAGE, bestiary_playing());
  if (which == BANDS_LIST) go(BANDS_PAGE, 0);
  if (which == MUSIC_LIST) go(MUSIC_PAGE, 0);
}
int catalog_is_open(void) { return page != CLOSED; }

static int next_band(int at, int way) {  // The next known one, around the list.
  Band band;
  int rows = bands_rows();
  for (int i = 0; i < rows; i++) if (bands_of(at = (at + way + rows) % rows, &band)) break;
  return at;
}

static void back(char *game) {
  if (page == MUSIC_PAGE && music_changed) *sounds(game, WANTED) = music_before, music_changed = 0, log_line("music: %d again", music_before);
  if (page == ENEMY_PAGE) {
    Enemy one;
    places[ENEMIES_PAGE].at = bestiary_enemy(enemy, &one);
  }
  page = page == ENEMY_PAGE ? ENEMIES_PAGE : page == ENEMIES_PAGE ? TALES_PAGE : page == BAND_PAGE ? BANDS_PAGE : CLOSED;
}

void catalog_update(char *game, uint32_t pressed, uint32_t repeated) {
  int count = count_of(), *at = &places[page].at, side = repeated & LEFT ? -1 : repeated & RIGHT ? 1 : 0;
  Band band;
  if (pressed & BACK) {
    back(game);
  } else if (page == ENEMY_PAGE && side) {
    enemy = (enemy + side + bestiary_known()) % bestiary_known();
  } else if (page == BAND_PAGE && side) {
    places[BANDS_PAGE].at = next_band(places[BANDS_PAGE].at, side);
  } else if (!count) {
    return;
  } else if (pressed & OK) {
    if (page == TALES_PAGE) tale = *at, bestiary_show(tale), go(ENEMIES_PAGE, 0);
    else if (page == ENEMIES_PAGE && bestiary_first(*at) >= 0) enemy = bestiary_first(*at), page = ENEMY_PAGE;
    else if (page == BANDS_PAGE && bands_of(*at, &band)) page = BAND_PAGE;
    else if (page == MUSIC_PAGE) ask(game, track_on(game) == *at ? SILENCE : tracks[*at].number);
    else return;
  } else if (repeated & UP) {
    *at = (*at + count - 1) % count;
  } else if (repeated & DOWN) {
    *at = (*at + 1) % count;
  } else if (side) {  // A page.
    *at += side * SEEN;
    if (*at < 0) *at = 0;
    if (*at >= count) *at = count - 1;
  } else {
    return;
  }
  g_fn_80066B74(game + SOUND, 0);
}

// --- What is drawn ---
static int left, layer;
static char *drawing;

static void text(int x, int y, const char *what, int color) { g_fn_80067F60(drawing, what, left + x, y, layer, color); }
static void centered(int x, int y, int width, const char *what, int color) { g_fn_80067A78(drawing, what, left + x, y, width, layer, color); }

enum { WIDE_LETTER = 25, NARROW_LETTER = 14 };
static int width_of(const char *what, int letters) {
  const uint8_t *widths = g_lbl_802A9610 + *(uint16_t *)(g_lbl_802A9610 + 0x22);
  int width = 0;
  if (language_started() == LANGUAGE_JAPANESE) {  // Two bytes a letter, all as wide.
    for (; *what; what++) if ((uint8_t)*what >= 0x81) width += WIDE_LETTER, what += what[1] != 0; else width += NARROW_LETTER;
    return width;
  }
  for (; *what && letters--; what++) {  // As the game does: spaces and numbers are always the same.
    uint8_t c = (uint8_t)*what;
    width += c < ' ' ? 0 : c == ' ' ? 8 : c >= '0' && c <= '9' ? 12 : widths[c - ' '] * g_lbl_802A8D44 / 100 - 1;
  }
  return width;
}
static void at_right(int width, int y, const char *what, int color) { text(width - MARGIN - width_of(what, 1000), y, what, color); }

// Broken where it has to be. Returns where the next line would go.
static int wrapped(int y, int width, int most, const char *what, int color) {
  char line[128];
  while (*what && most-- > 0) {
    int fits = 0, n = 0;
    for (; what[n] && what[n] != '\n' && n < (int)sizeof line - 1 && width_of(what, n + 1) <= width; n++) if (what[n] == ' ') fits = n;
    if (!what[n] || what[n] == '\n' || !fits) fits = n;
    if (!fits && *what != '\n') return y;
    memcpy(line, what, fits), line[fits] = 0;
    text(MARGIN, y, line, color);
    for (what += fits; *what == ' ' || *what == '\n'; what++) if (*what == '\n') { what++; break; }
    y += LINE;
  }
  return y;
}

static const char *draw_list(char *game, int top, int width) {
  static const char *const titles[] = {[TALES_PAGE] = "Bestiary", [BANDS_PAGE] = "Bands", [MUSIC_PAGE] = "Music"};
  int count = count_of(), at = places[page].at, *first = &places[page].first, on = page == MUSIC_PAGE ? track_on(game) : -1, last_known = 0;
  char number[32];
  if (at < *first) *first = at;
  if (at >= *first + SEEN) *first = at - SEEN + 1;
  centered(0, top + 22, width, page == ENEMIES_PAGE ? bestiary_tale(tale) : said(titles[page]), WHITE);
  if (page == ENEMIES_PAGE) snprintf(number, sizeof number, said("%d of %d"), bestiary_rows_known(), count);
  else if (page == BANDS_PAGE) snprintf(number, sizeof number, said("%d of %d"), bands_known(), count);
  else snprintf(number, sizeof number, said("%d of %d"), at + 1, count);
  if (page != TALES_PAGE) at_right(width, top + 22, number, YELLOW);
  for (int i = *first; i < count && i < *first + SEEN; i++) {
    int y = top + FIRST + (i - *first) * PITCH, known = 1;
    if (page == TALES_PAGE) {
      text(66, y, bestiary_tale(i), WHITE);
      bestiary_show(i);
      snprintf(number, sizeof number, said("%d of %d"), bestiary_rows_known(), bestiary_rows());
      at_right(width, y, number, WHITE);
    } else if (page == ENEMIES_PAGE) {
      Enemy one;
      if ((known = bestiary_first(i) >= 0)) {
        bestiary_enemy(bestiary_first(i), &one);
        text(66, y, one.name, WHITE);
        snprintf(number, sizeof number, said("HP %d"), one.hp);
        at_right(width, y, number, WHITE);
      }
    } else if (page == BANDS_PAGE) {
      Band one;
      if ((known = bands_of(i, &one))) {
        text(66, y, one.name, WHITE);
        snprintf(number, sizeof number, said("MP %d"), one.mp);
        at_right(width, y, number, WHITE);
      }
    } else {
      text(66, y, tracks[i].name, WHITE);
      if (i == on) at_right(width, y, said("Playing"), YELLOW);
    }
    if (!known) text(66, y, "? ? ? ?", GREY);
    if (i == at) g_fn_80014AD8(game, left + MARGIN, y + 3, layer, 0, 255), last_known = known;
  }
  if (*first) centered(0, top + FIRST - 18, width, "...", GREY);
  if (*first + SEEN < count) centered(0, top + FIRST + SEEN * PITCH - 12, width, "...", GREY);
  if (!count) return said("The game has not read them.");
  switch (page) {
    case TALES_PAGE: return said("The enemies you have beaten in each tale.");
    case ENEMIES_PAGE: return said(last_known ? "A: See it. Left and right: a page." : "You have not beaten it in this tale.");
    case BANDS_PAGE: return said(last_known ? "A: See it. Left and right: a page." : "No one has learned it yet.");
    default: return said(at == on ? "A: Stop it. Left and right: a page." : "A: Play it. Left and right: a page.");
  }
}

static const char *listed(char *to, size_t size, const char *const *names, int count, int bits) {
  size_t used = 0;
  snprintf(to, size, "-");
  for (int i = 0; i < count && used < size; i++) if (bits >> i & 1) used += snprintf(to + used, size - used, "%s%s", used ? ", " : "", said(names[i]));
  return to;
}

static int facts_top;
static void fact(int line, int x, int value_x, const char *name, const char *value) {
  text(x, facts_top + line * FACT, said(name), YELLOW);
  text(value_x, facts_top + line * FACT, value, WHITE);
}
#define NUMBER(line, x, value_x, name, ...) (snprintf(value, sizeof value, __VA_ARGS__), fact(line, x, value_x, name, value))

static const char *draw_enemy(char *game, int top, int width) {
  static const char *const elements[] = {"Fire", "Ice", "Lightning", "Dark", "Holy", "Projectiles"};
  static const char *const races[] = {"Dragon", "Machine", "Demon", "Ghost", "Giant", "Slime", "Mage", "Undead"};
  static char note[96];
  enum { X = MARGIN, VALUE = 112, X2 = 206, VALUE2 = 312, LONG = 160 };
  char value[160];
  Enemy one;
  if (bestiary_enemy(enemy, &one) < 0) return "";
  facts_top = top + FIRST;
  centered(0, top + 22, width, one.name, WHITE);
  if (one.boss) at_right(width, top + 22, said("Boss"), YELLOW);
  NUMBER(0, X, VALUE, "Level", "%d", one.level), NUMBER(0, X2, VALUE2, "HP", "%d", one.hp);
  NUMBER(1, X, VALUE, "EXP", "%d", one.exp), NUMBER(1, X2, VALUE2, "Gil", "%d", one.gil);
  NUMBER(2, X, VALUE, "Attack", one.hits > 1 ? "%d x %d" : "%d", one.attack, one.hits), NUMBER(2, X2, VALUE2, "Defense", "%d", one.defense);
  NUMBER(3, X, VALUE, "Magic", "%d", one.magic), NUMBER(3, X2, VALUE2, "Magic Def.", "%d", one.magic_defense);
  NUMBER(4, X, VALUE, "Speed", one.fastest > one.slowest ? "%d - %d" : "%d", one.slowest, one.fastest);
  picture_show(game, one.picture, one.palette, left + 384, facts_top, width - 384 - MARGIN + 8, 5 * FACT);
  fact(5, X, LONG, "Race", listed(value, sizeof value, races, 8, one.races));
  fact(6, X, LONG, one.weak & STRONGLY ? "Very weak to" : "Weak to", listed(value, sizeof value, elements, 6, one.weak));
  fact(7, X, LONG, one.resists & ABSORBS ? "Absorbs" : one.resists & STRONGLY ? "Immune to" : "Resists", listed(value, sizeof value, elements, 6, one.resists));
  fact(8, X, LONG, "Steal", *one.drops[0] ? one.drops[0] : "-");
  char drops[32] = "Drops";
  if (one.chance > 0 && *one.drops[0]) {
    snprintf(drops, sizeof drops, said("Drops (%d %%)"), one.chance);
    NUMBER(9, X, LONG, drops, "%s%s%s", one.drops[0], *one.drops[1] ? ", " : "", one.drops[1]);
    if (*one.drops[2]) NUMBER(10, X, LONG, "Rarer", "%s%s%s", one.drops[2], *one.drops[3] ? ", " : "", one.drops[3]);
  } else {
    fact(9, X, LONG, drops, "-");
  }
  snprintf(note, sizeof note, said("Beaten: %d. Left and right: others."), one.times);
  return note;
}

// Names and values in one row, from margin to margin: how wide they are changes with the language and the letters.
typedef struct { const char *name; char value[32]; } Fact;
static void row(int width, const Fact *facts, int count) {
  enum { CLOSE = 8, ALL = 1000 };
  int x = MARGIN, room = width - 2 * MARGIN;
  for (int i = 0; i < count; i++) room -= width_of(said(facts[i].name), ALL) + CLOSE + width_of(facts[i].value, ALL);
  for (int i = 0; i < count; i++) {
    int value_x = x + width_of(said(facts[i].name), ALL) + CLOSE;
    fact(0, x, value_x, facts[i].name, facts[i].value);
    x = value_x + width_of(facts[i].value, ALL) + room / (count - 1);
  }
}

// Who takes part, side by side, with the command each one has to choose.
static void draw_band(char *game, int top, int width) {
  enum { EACH = 100, PEOPLE = 52, HIGH = 50, BOTTOM = 426 };
  char command[49];
  Fact facts[] = {{"MP", ""}, {"Charge", ""}, {"Target", ""}};
  Band one;
  if (!bands_of(places[BANDS_PAGE].at, &one)) return;
  facts_top = top + FIRST;
  centered(0, top + 22, width, one.name, WHITE);
  at_right(width, top + 22, one.flags & ULTIMATE ? said("Ultimate") : one.flags & FROM_STORY ? said("From the story") : "", YELLOW);
  snprintf(facts[0].value, sizeof facts[0].value, said("%d each"), one.mp);
  snprintf(facts[1].value, sizeof facts[1].value, one.charge ? "%.3g" : said("None"), one.charge / 16.0);
  snprintf(facts[2].value, sizeof facts[2].value, "%s", said(one.targets & ON_ALLIES ? "All allies" : one.targets & ON_ENEMY ? "One enemy" : one.targets & ON_ENEMIES ? "All enemies" : "Automatic"));
  row(width, facts, 3);
  int two = 0, y = facts_top + PEOPLE + HIGH;
  for (int i = 0; i < one.members; i++) {
    int x = width / 2 + (2 * i - one.members) * EACH / 2;
    picture_show(game, one.member[i].picture, one.member[i].palette, left + x, facts_top + FACT + 6, EACH, HIGH);
    centered(x, y - 12, EACH, one.member[i].name, YELLOW);
    snprintf(command, sizeof command, "%s", one.member[i].command);
    char *second = width_of(command, 48) > EACH - 4 ? strrchr(command, ' ') : 0;
    if (second) *second++ = 0, two = 1;
    centered(x, y - 12 + LINE, EACH, command, WHITE);
    if (second) centered(x, y - 12 + 2 * LINE, EACH, second, WHITE);
  }
  y += (two ? 3 : 2) * LINE - 6;
  int own = language_started() == LANGUAGE_JAPANESE ? 1 : 2, room = (top + BOTTOM - y) / LINE;  // The game's lines are the last.
  if (one.effect) y = wrapped(y, width - 2 * MARGIN, room - own, one.effect, WHITE);
  else own = room;
  wrapped(y, width - 2 * MARGIN, own, one.text, 0xc0c0c0ff);
}

void catalog_draw(char *game, int x, int top, int width, int at_layer) {
  const char *note = "";
  drawing = game + DRAWING, left = x, layer = at_layer;
  if (page == ENEMY_PAGE) note = draw_enemy(game, top, width);
  else if (page == BAND_PAGE) draw_band(game, top, width);
  else note = draw_list(game, top, width);
  if (*note) text(MARGIN, top + ABOUT, note, WHITE);
}
