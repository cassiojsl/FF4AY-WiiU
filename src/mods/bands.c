// Adapted from ff4tay-recomp's band_list.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
#include "mods/bands.h"

#include <stdio.h>
#include <string.h>

#include "log.h"
#include "mods/choices.h"
#include "mods/pictures.h"
#include "mods/regs.h"
#include "mods/texts.h"
#include "save/folder.h"

enum { MOST = 128, BYTES = 0x274, MP = 0xc1, CHARGE = 0xc2, FLAGS = 0xc3, TARGETS = 0xc4, MEMBERS = 0xc5, WHO = 0xc6, COMMAND = 0xcb, NAME = 0xf4, TEXT = 0x134 };
enum { COMMAND_BYTES = 0x224, COMMAND_NAME = 0xc2 };
enum { RECORDS = 0x1844, RECORD_BYTES = 0x26c, CHARACTERS = 40, LEARNED = 0x1c8, PLACES = 24, EVERY = 30 };
#define FILE_NAME "bands.txt"
static const uint8_t never_learned[] = {45, 50};  // Blizzara Storm and Flame Zapper: no one gets them without HIDDEN_BANDS.

// By the number of the character: the name, the sheet of poses and its colors.
static const struct { const char *name; int picture, palette; } characters[] = {
  {"Cecil", 0, 0}, {"Hooded Man", 1, 0}, {"Rosa", 2, 0}, {"Rydia", 3, 0}, {"Cid", 4, 0}, {"Edward", 5, 0}, {"Yang", 6, 0}, {"Palom", 7, 0}, {"Porom", 8, 0}, {"Edge", 9, 0},
  {"Fusoya", 10, 0}, {"Golbez", 11, 0}, {"Ceodore", 12, 0}, {"Ursula", 13, 0}, {"Luca", 14, 0}, {"Leonora", 15, 0}, {"Harley", 16, 0}, {"Kain", 17, 0}, {"Gekkou", 18, 0}, {"Izayoi", 19, 0},
  {"Zangetsu", 20, 0}, {"Tsukinowa", 21, 0}, {"Biggs", 31, 0}, {"Wedge", 31, 1}, {"Calca", 22, 0}, {"Brina", 23, 0}, {"Kain", 24, 0}, {"Elder", 25, 0}, {"Monk", 30, 0}, {"Monk", 30, 1},
  {"Golbez", 32, 0}, {"Kain", 1, 0}, {"Black Mage", 26, 0}, {"White Mage", 27, 0}, {"Young Palom", 28, 0}, {"Young Porom", 29, 0}};

static uint32_t records, commands;
static int count, command_count, was_read;
static uint8_t known[MOST];

void bands_loaded(uint32_t from, int how_many) { if (how_many <= MOST) records = from, count = how_many; }
void bands_commands_loaded(uint32_t from, int how_many) { commands = from, command_count = how_many; }

void bands_moved(uint32_t from, uint32_t to) {
  if (from && records == from) records = to;
  if (from && commands == from) commands = to;
}

static void read_file(void) {
  char line[96];
  int number;
  was_read = 1;
  FILE *file = folder_file(FOLDER_HOME "/" FILE_NAME, "r");
  while (file && fgets(line, sizeof line, file)) if (sscanf(line, "%d", &number) == 1 && number >= 0 && number < MOST) known[number] = 1;
  if (file) fclose(file);
}

static void write_file(void) {
  FILE *file = folder_file("/tmp/" FILE_NAME, "w");
  if (!file) return;
  int whole = fputs("# The Bands learned: number and name.\n", file) >= 0;
  for (int i = 0; i < count; i++) if (known[i] && fprintf(file, "%d %.*s\n", i, BAND_LETTERS, (const char *)records + i * BYTES + NAME) < 0) whole = 0;
  if (fclose(file)) whole = 0;
  if (!whole || !folder_replace(FILE_NAME)) log_line("bands: could not be written");
}

// Each character has places for the Bands they know, with their numbers and then -1. Looking there, it does not matter how they were learned.
// While they are not filled yet they are all 0.
void bands_look(uint32_t game) {
  static int frame;
  int more = 0;
  if (!records || !count || ++frame % EVERY) return;
  if (!was_read) read_file();
  for (int i = 0; i < CHARACTERS; i++) {
    uint32_t list = game + RECORDS + i * RECORD_BYTES + LEARNED;
    if (word(list) == word(list + 4)) continue;
    for (int n = 0; n < PLACES; n++) {
      uint32_t band = word(list + 4 * n);
      if (band < (uint32_t)count && !known[band]) known[band] = 1, more++, log_line("bands: %d is known", (int)band);
    }
  }
  if (more) write_file();
}

static int is_hidden(int band) {
  for (size_t i = 0; i < sizeof never_learned; i++) if (never_learned[i] == band) return 1;
  return 0;
}
static int is_listed(int band) { return known[band] || !is_hidden(band) || choice(HIDDEN_BANDS); }

int bands_rows(void) {
  int rows = 0;
  for (int i = 0; i < count; i++) rows += is_listed(i);
  return rows;
}

int bands_known(void) {
  int rows = 0;
  for (int i = 0; i < count; i++) rows += known[i];
  return rows;
}

static void letters(char *to, uint32_t from, int most) { snprintf(to, most + 1, "%.*s", most, (const char *)from); }

int bands_of(int row, Band *out) {
  static Texts effects;
  int band = 0;
  for (;; band++) {
    if (band >= count) return 0;
    if (is_listed(band) && !row--) break;
  }
  if (!known[band]) return 0;
  if (!effects.texts) texts_read(&effects, "fs:/vol/content/texts/bands_catalog.txt");
  uint32_t at = records + band * BYTES;
  memset(out, 0, sizeof *out);
  letters(out->name, at + NAME, BAND_LETTERS), letters(out->text, at + TEXT, 2 * BAND_LETTERS);
  out->mp = byte(at + MP), out->charge = byte(at + CHARGE), out->flags = byte(at + FLAGS), out->targets = byte(at + TARGETS), out->members = byte(at + MEMBERS);
  if (is_hidden(band)) out->flags &= ~FROM_STORY;
  if (out->members > BAND_MEMBERS) out->members = BAND_MEMBERS;
  out->effect = texts_of(&effects, out->name, band);
  for (int m = 0; m < out->members; m++) {
    uint32_t who = byte(at + WHO + m), command = byte(at + COMMAND + m);
    int named = who < sizeof characters / sizeof *characters;
    out->member[m].name = named ? characters[who].name : "?";
    out->member[m].picture = named ? CHARACTERS_FROM + characters[who].picture : -1;
    out->member[m].palette = named ? characters[who].palette : 0;
    if (command < (uint32_t)command_count) letters(out->member[m].command, commands + command * COMMAND_BYTES + COMMAND_NAME, 48);
  }
  return 1;
}
