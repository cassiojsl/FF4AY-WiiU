// Adapted from ff4tay-recomp's bestiary.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
#include "mods/bestiary.h"
#include "mods/words.h"

#include <stdio.h>
#include <string.h>

#include "log.h"
#include "mods/bestiary_lists.h"
#include "mods/regs.h"
#include "save/folder.h"

enum { MOST = 1024, ITEMS = 512, ENEMY_BYTES = 0xa4, ITEM_BYTES = 0x350, ITEM_AT = 0xf0, NAME_AT = 0x62, NAME_BYTES = 0x20, EDWARD = 6, LATER = 90 };
static const char *const words[TALES] = {"ceodore", "rydia", "yang", "palom", "edge", "porom", "edward", "kain", "lunarians", "crystals1", "crystals2", "crystals3", "crystals4"};
static const char *const names[TALES] = {"Ceodore's Tale", "Rydia's Tale", "Yang's Tale", "Palom's Tale", "Edge's Tale", "Porom's Tale", "Edward's Tale", "Kain's Tale",
                                         "The Lunarians' Tale", "The Crystals, Part 1", "The Crystals, Part 2", "The Crystals, Part 3", "The Crystals, Part 4"};
#define FILE_NAME "bestiary.txt"

static int times[TALES][MOST], playing = -1, was_read, waits;
static uint8_t records[MOST][ENEMY_BYTES];
static char items_named[ITEMS][NAME_BYTES + 1];
static int count;
static int shown, listed[MOST], row_of[MOST], listed_count, rows;  // Of the tale shown: its enemies, name by name.

static void read_file(void) {
  char line[128], word_[32], rest[2];
  int odd = 0, enemy, number;
  was_read = 1;
  FILE *file = folder_file(FOLDER_HOME "/" FILE_NAME, "r");
  while (file && fgets(line, sizeof line, file)) {
    if (*line == '#' || *line == '\n' || *line == '\r') continue;
    int right = sscanf(line, "%31s %d %d %1s", word_, &enemy, &number, rest) == 3 && enemy >= 0 && enemy < MOST && number > 0, t = 0;
    while (t < TALES && strcmp(word_, words[t])) t++;
    if (right && t < TALES) times[t][enemy] = number;
    else odd++;
  }
  if (file) fclose(file);
  if (odd) log_line("bestiary: %d lines make no sense", odd), folder_keep(FILE_NAME);
}

void bestiary_save(void) {
  if (!waits) return;
  waits = 0;
  FILE *file = folder_file("/tmp/" FILE_NAME, "w");
  if (!file) return;
  int whole = fputs("# The enemies beaten: the tale, the number of the enemy, and how many times.\n", file) >= 0;
  for (int t = 0; t < TALES; t++) for (int e = 0; e < MOST; e++) if (times[t][e] && fprintf(file, "%s %d %d\n", words[t], e, times[t][e]) < 0) whole = 0;
  if (fclose(file)) whole = 0;
  if (!whole || !folder_replace(FILE_NAME)) log_line("bestiary: could not be written");
}

void bestiary_frame(void) {
  if (waits == 1) bestiary_save();
  else if (waits) waits--;
}

static void letters(char *to, uint32_t from) {
  int i = 0;
  for (; i < NAME_BYTES && byte(from + i); i++) to[i] = (char)byte(from + i);
  to[i] = 0;
}

// Edward's Tale has a table of its own, shorter, so the one kept is the other, which the game reads as it starts. What changes in his is in of_edward.
void bestiary_loaded(int tale, uint32_t enemies, uint32_t enemy_count, uint32_t items) {
  if (!was_read) read_file();
  playing = tale >= 0 && tale < TALES ? tale : -1;
  if (!enemies || !items || enemy_count > MOST || (int)enemy_count <= count) return;
  count = (int)enemy_count;
  memcpy(records, (const void *)enemies, count * ENEMY_BYTES);
  for (int i = 1; i < ITEMS; i++) letters(items_named[i], items + i * ITEM_BYTES + ITEM_AT);
}

void bestiary_beaten(uint32_t enemy) {
  if (playing < 0 || enemy >= (uint32_t)count) return;
  times[playing][enemy]++, waits = LATER;
  log_line("bestiary: %s %d %d", words[playing], (int)enemy, times[playing][enemy]);
}

int bestiary_playing(void) { return playing < 0 ? 0 : playing; }
const char *bestiary_tale(int tale) { return said(names[tale]); }

static const char *name_at(int enemy) { return (const char *)records[enemy] + NAME_AT; }

static void add(int enemy) {
  if (enemy < 0 || enemy >= count || !*name_at(enemy)) return;
  int at = listed_count, row = rows;
  for (int i = 0; i < listed_count; i++) {
    if (listed[i] == enemy) return;
    if (!strncmp(name_at(listed[i]), name_at(enemy), NAME_BYTES)) at = i + 1, row = row_of[i];
  }
  memmove(listed + at + 1, listed + at, (listed_count - at) * sizeof *listed);
  memmove(row_of + at + 1, row_of + at, (listed_count - at) * sizeof *row_of);
  listed[at] = enemy, row_of[at] = row, listed_count++;
  if (row == rows) rows++;
}

void bestiary_show(int tale) {
  shown = tale, listed_count = rows = 0;
  for (const int16_t *enemy = of_tale[tale]; *enemy >= 0; enemy++) add(*enemy);
  for (int i = 0; i < count; i++) if (times[tale][i]) add(i);
}

static int is_known(int at) { return times[shown][listed[at]] > 0; }
int bestiary_rows(void) { return rows; }
int bestiary_known(void) {
  int known = 0;
  for (int i = 0; i < listed_count; i++) known += is_known(i);
  return known;
}
int bestiary_first(int row) {
  for (int i = 0, known = 0; i < listed_count; i++) {
    if (is_known(i) && row_of[i] == row) return known;
    known += is_known(i);
  }
  return -1;
}
int bestiary_rows_known(void) {
  int known = 0;
  for (int row = 0; row < rows; row++) known += bestiary_first(row) >= 0;
  return known;
}

static void name_item(char *to, int item) { snprintf(to, ENEMY_NAME, "%s", item > 0 && item < ITEMS ? items_named[item] : ""); }

int bestiary_enemy(int known, Enemy *out) {
  int at = 0;
  for (; at < listed_count; at++) if (is_known(at) && !known--) break;
  if (at == listed_count) return -1;
  const uint8_t *r = records[listed[at]];
#define TWO(place) ((int16_t)(r[place] << 8 | r[(place) + 1]))
#define FOUR(place) ((int)((uint32_t)r[place] << 24 | r[(place) + 1] << 16 | r[(place) + 2] << 8 | r[(place) + 3]))
  *out = (Enemy){.level = r[0x20], .hp = FOUR(0x24), .exp = FOUR(0x28), .gil = FOUR(0x2c), .hits = TWO(0x30), .attack = TWO(0x32), .defense = TWO(0x38), .magic_defense = TWO(0x3e),
                 .slowest = TWO(0x42), .fastest = TWO(0x44), .magic = TWO(0x46), .boss = (r[0x48] & 6) != 0, .races = r[0x49], .resists = r[0x4a], .weak = r[0x4b],
                 .picture = TWO(0x5a), .palette = TWO(0x5c), .chance = (int8_t)r[0x50], .times = times[shown][listed[at]]};
  snprintf(out->name, sizeof out->name, "%.*s", NAME_BYTES, name_at(listed[at]));
  for (int d = 0; d < DROPS; d++) name_item(out->drops[d], TWO(0x52 + 2 * d));
  for (size_t i = 0; shown == EDWARD && i < sizeof of_edward / sizeof *of_edward; i++) {
    if (of_edward[i].enemy != listed[at]) continue;
    out->gil = of_edward[i].gil;
    for (int d = 0; d < DROPS; d++) name_item(out->drops[d], of_edward[i].drops[d]);
  }
  return row_of[at];
}
