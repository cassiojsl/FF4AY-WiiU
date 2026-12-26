// Descriptions that say what Bands, commands and spells really do, in English. The other languages have their own records, so these never go
// over a translation. Adapted from ff4tay-recomp's mods.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
#include "mods/texts.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "mods/bands.h"
#include "mods/choices.h"
#include "mods/regs.h"

enum { BANDS, COMMANDS, SPELLS, TABLES, TEXT_BYTES = 0x80, MOST_RECORDS = 1024 };
// Where the records and their count are, in what the function that loads them is given, and what is where in each. Narrow: the same
// description for the window to choose who a spell is cast on, or 0.
static const struct { const char *file; uint32_t count, records, bytes, name, name_bytes, text, narrow; } tables[TABLES] = {
  {"bands", 0x2bc, 0x2c0, 0x274, 0xf4, 0x40, 0x134, 0},
  {"commands", 0x2b4, 0x2b8, 0x224, 0xc2, 0x30, 0xf2, 0},
  {"spells", 0x1d5e4, 0x1d5e0, 0x346, 0xe6, 0x30, 0x116, 0x196}};

static void to_latin1(char *line) {
  char *to = line;
  for (const char *from = line; *from; from++) *to++ = (*from & 0xfe) == 0xc2 && from[1] ? from++, (char)((from[-1] & 3) << 6 | (*from & 0x3f)) : *from;
  *to = 0;
}

void texts_read(Texts *to, const char *path) {
  char line[256];
  int room = 0;
  FILE *file = fopen(path, "rb");
  if (!file) log_line("texts: %s could not be read", path);
  while (file && fgets(line, sizeof line, file)) {
    line[strcspn(line, "\r\n")] = 0;
    to_latin1(line);
    size_t length = strlen(line);
    if (!length || *line == '#') continue;
    if (*line == '[') {
      if (to->count == room) {
        Text *more = realloc(to->texts, (size_t)(room += 128) * sizeof *more);
        if (!more) break;
        to->texts = more;
      }
      Text *text = &to->texts[to->count++];
      line[length - 1] = 0, text->number = -1, *text->text = 0;
      char *mark = strstr(line, " #");
      if (mark) text->number = atoi(mark + 2), *mark = 0;
      snprintf(text->name, sizeof text->name, "%.63s", line + 1);
    } else if (to->count) {
      char *text = to->texts[to->count - 1].text;
      size_t used = strlen(text);
      snprintf(text + used, sizeof to->texts->text - used, "%s%s", used ? "\n" : "", line);
    }
  }
  if (file) fclose(file);
}

const char *texts_of(const Texts *texts, const char *name, int number) {
  for (int i = 0; i < texts->count; i++) {
    const Text *text = &texts->texts[i];
    if ((text->number < 0 || text->number == number) && !strcmp(text->name, name)) return text->text;
  }
  return 0;
}

static void put(uint32_t at, const char *text) {
  size_t length = strlen(text);
  for (uint32_t n = 0; n < TEXT_BYTES; n++) put_byte(at + n, n < length && n < TEXT_BYTES - 1 ? (uint8_t)text[n] : 0);
}

static void put_narrow(uint32_t at, const char *text) {
  enum { LETTERS = 18, LINES = 6 };
  char split[TEXT_BYTES] = "";
  size_t used = 0;
  int lines = 1, line = 0;
  for (const char *from = text; *(from += strspn(from, " \n"));) {
    int length = (int)strcspn(from, " \n");
    if (used + (size_t)length + 2 > TEXT_BYTES) break;
    if (line && line + 1 + length > LETTERS) {
      if (lines++ == LINES) break;
      split[used++] = '\n', line = 0;
    } else if (line) split[used++] = ' ', line++;
    memcpy(split + used, from, (size_t)length);
    used += (size_t)length, line += length, from += length;
  }
  split[used] = 0;
  put(at, split);
}

int texts_write(const Texts *texts, int table, uint32_t records, uint32_t count) {
  int changed = 0;
  for (uint32_t i = 0; i < count; i++) {
    uint32_t record = records + i * tables[table].bytes;
    char name[0x41];
    snprintf(name, sizeof name, "%.*s", (int)tables[table].name_bytes, (const char *)(record + tables[table].name));
    const char *text = texts_of(texts, name, (int)i);
    if (!text) continue;
    put(record + tables[table].text, text);
    if (tables[table].narrow) put_narrow(record + tables[table].narrow, text);
    changed++;
  }
  return changed;
}

static void loaded(int table, uint32_t context) {
  static Texts texts[TABLES];
  uint32_t records = word(context + tables[table].records), count = word(context + tables[table].count);
  if (table == BANDS) bands_loaded(records, (int)count);
  if (table == COMMANDS) bands_commands_loaded(records, (int)count);
  if (!choice(DESCRIPTIONS) || !records || count > MOST_RECORDS) return;
  if (!texts[table].texts) {
    char path[64];
    snprintf(path, sizeof path, "fs:/vol/content/texts/%s.txt", tables[table].file);
    texts_read(&texts[table], path);
  }
  log_line("texts: %s: %d of %u changed", tables[table].file, texts_write(&texts[table], table, records, count), (unsigned)count);
}

void hook_bands_loaded(uint32_t battle) { loaded(BANDS, battle); }
void hook_commands_loaded(uint32_t battle) { loaded(COMMANDS, battle); }
void hook_spells_loaded(uint32_t game) { loaded(SPELLS, game); }
