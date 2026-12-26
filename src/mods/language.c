// The game has its texts in Japanese, English and French, one after the other in each file. As it reads one, the French are changed for the
// translated ones, and it is started in French. What has no translation is shown in English.
#include "mods/language.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "log.h"
#include "mods/choices.h"
#include "mods/language_files.h"

enum { MENUS = 1 };  // Of files.
enum { JAPANESE = 0 };  // Which text of a record of the menus.
enum { MOST_STRINGS = 8, MOST_PAIRS = 3, MOST_BYTES = 0x4000, SLOTS = 1 << 13, MOST_SIZE = 0x400000 };

// How many bytes come before the texts, how many texts each record has, which is the French one of each English one, and the room the
// game keeps for it, in letters, with the zero at the end.
typedef struct { int english, french, room; } Pair;
typedef struct { const char *name; int header, strings, pair_count; Pair pairs[MOST_PAIRS]; } File;
static const File files[FILES] = {  // In the order of language_names.
    {"fld/message.dat", 0, 3, 1, {{1, 2, 0x400}}},
    {"progmes.dat", 2, 3, 1, {{1, 2, 0x200}}},
    {"btlmessage_wii.dat", 2, 3, 1, {{1, 2, 0x100}}},
    {"btleventmessage_wii.dat", 2, 3, 1, {{1, 2, 0x100}}},
    {"abilityname.dat", 2, 4, 2, {{0, 2, 0x30}, {1, 3, 0x80}}},
    {"bandname.dat", 2, 4, 2, {{0, 2, 0x40}, {1, 3, 0x80}}},
    {"charname.dat", 2, 3, 1, {{1, 2, 0x40}}},
    {"wii_jobname.dat", 2, 3, 1, {{1, 2, 0x40}}},
    {"wii_scenarioname.dat", 2, 6, 2, {{2, 4, 0x100}, {3, 5, 0x100}}},
    {"wii_mapname.dat", 2, 6, 2, {{2, 4, 0x80}, {3, 5, 0x80}}},
    {"itemname.dat", 2, 8, 3, {{2, 5, 0x30}, {3, 6, 0x80}, {4, 7, 0x80}}},
    {"magicname.dat", 2, 6, 3, {{0, 3, 0x30}, {1, 4, 0x80}, {2, 5, 0x80}}},
    {"monstername.dat", 2, 2, 1, {{0, 1, 0x20}}},
};
const char *const language_names[FILES] = {"dialogue", "menus", "battle", "battle_dialogue", "commands", "bands", "characters", "jobs", "tales", "places", "items", "spells", "enemies"};
const char *const language_folders[2] = {"spanish", "portuguese"};
static const char *const marks[2] = {"\n[es]", "\n[pt]"};

// The texts of a file, by the print of their English one. Number: the only record it is for, or -1.
typedef struct Text { uint64_t print; char *translated; int number; struct Text *next; } Text;
static Text **both[2][FILES];  // Spanish and Portuguese, each read when it is needed.
#define tables both[started == LANGUAGE_PORTUGUESE]
static char where[128];
static int started;

void language_open(const char *folder) {
  snprintf(where, sizeof where, "%s", folder);
  language_again();
}
void language_again(void) {
  started = choice(LANGUAGE);
  if (started >= LANGUAGE_SPANISH && !language_has(started)) log_line("language: the files of %s are not all there, so the game is in English", language_folders[started - LANGUAGE_SPANISH]), started = LANGUAGE_ENGLISH;
}
int language_started(void) { return started; }
void language_begin(int language) { started = language; }

void language_path(char *path, size_t size, int language, int file) {
  snprintf(path, size, "%s/translations/%s/%s.txt", where, language_folders[language - LANGUAGE_SPANISH], language_names[file]);
}

int language_has(int language) {
  char path[256];
  struct stat about;
  if (language < LANGUAGE_SPANISH) return 1;
  for (int i = 0; i < FILES; i++) {
    language_path(path, sizeof path, language, i);
    if (stat(path, &about) || !about.st_size) return 0;
  }
  return 1;
}

// FNV-1a, 64 bits, of the UTF-8 bytes of an English text, once tidied: the translations carry it instead of the game's own text.
static uint64_t print_of(const char *text) {
  uint64_t hash = 14695981039346656037ull;
  while (*text) hash = (hash ^ (uint8_t)*text++) * 1099511628211ull;
  return hash;
}

static int is_blank(char c) { return c == ' ' || c == '\n' || c == '\r'; }

// Without what comes before and after it, nor the spaces at the end of its lines: an editor may take them off.
static char *tidy(char *text) {
  while (is_blank(*text)) text++;
  char *to = text;
  for (const char *from = text; *from; from++) {
    if (*from == '\r') continue;
    if (*from == '\n') while (to > text && to[-1] == ' ') to--;
    *to++ = *from;
  }
  while (to > text && is_blank(to[-1])) to--;
  *to = 0;
  return text;
}

// [en #0123456789abcdef], or [en 63 #...] for one record alone, and then [es] or [pt] and the text, until the next.
static void read_texts(int file, char *all) {  // From the line break put before the first.
  const char *mark = marks[started - LANGUAGE_SPANISH];
  int count = 0;
  for (char *at = strstr(all, "\n[en"), *next; at; at = next) {
    if ((next = strstr(at + 1, "\n[en"))) *next = 0;
    char *end = strchr(at + 1, ']'), *translated = strstr(at + 1, mark), *sharp = strchr(at + 1, '#');
    if (!end || !translated || !sharp || sharp > end || end > translated) continue;
    Text *text = malloc(sizeof *text);
    if (!text) return;
    text->number = at[4] == ' ' && isdigit((unsigned char)at[5]) ? atoi(at + 5) : -1;
    text->print = strtoull(sharp + 1, 0, 16);
    text->translated = tidy(translated + strlen(mark));
    Text **slot = &tables[file][text->print % SLOTS];
    text->next = *slot, *slot = text, count++;
  }
  log_line("language: %s: %d texts", language_names[file], count);
}

void language_texts(int file, char *text, uint32_t size) {
  char *all = malloc(size + 2);  // Kept, as the texts point into it.
  if (!all || (!tables[file] && !(tables[file] = calloc(SLOTS, sizeof **tables)))) return free(all);
  *all = '\n', memcpy(all + 1, text, size), all[size + 1] = 0;
  read_texts(file, all);
}

static void read_file(int file) {
  char path[256];
  struct stat about;
  if (!(tables[file] = calloc(SLOTS, sizeof **tables))) return;
  language_path(path, sizeof path, started, file);
  FILE *in = stat(path, &about) || about.st_size > MOST_SIZE ? 0 : fopen(path, "rb");
  char *all = in ? malloc((size_t)about.st_size) : 0;
  if (all && fread(all, 1, (size_t)about.st_size, in) == (size_t)about.st_size) language_texts(file, all, (uint32_t)about.st_size);
  else log_line("language: %s could not be read", path);
  free(all);
  if (in) fclose(in);
}

// What the game fills in: %s, %d and <K>. Both must have the same, in the same order, or it would take one thing for another.
static const char *next_code(const char *at, size_t *size) {
  for (; *at; at++) {
    *size = 0;
    if (*at == '%') {
      *size = 1 + strspn(at + 1, "0123456789.-+ l");
      if (at[*size]) ++*size;
    } else if (*at == '<' && strchr(at, '>')) {
      *size = (size_t)(strchr(at, '>') - at) + 1;
    }
    if (*size) return at;
  }
  return 0;
}

static int same_codes(const char *one, const char *other) {
  size_t a, b;
  for (;;) {
    one = next_code(one, &a), other = next_code(other, &b);
    if (!one || !other) return one == other;
    if (a != b || memcmp(one, other, a)) return 0;
    one += a, other += b;
  }
}

static const char *translate(int file, int number, const char *english) {
  static const char *const options[] = {"Options", "Options", "オプション", "Opciones", "Opções"};
  if (file == MENUS && !strcmp(english, "Purchase Add-On Content")) return options[started];  // See src/text.c.
  if (started < LANGUAGE_SPANISH) return 0;
  const char *found = 0;
  uint64_t print = print_of(english);
  for (const Text *text = tables[file][print % SLOTS]; text; text = text->next) {
    if (text->print != print) continue;
    if (text->number == number) { found = text->translated; break; }
    if (text->number < 0) found = text->translated;
  }
  return found && *found && same_codes(english, found) ? found : 0;
}

typedef struct { uint8_t *bytes; uint32_t used, room; } Made;

static int add(Made *made, const void *bytes, uint32_t count) {
  if (made->used + count > made->room) {
    uint32_t room = (made->used + count) * 5 / 4;
    uint8_t *larger = realloc(made->bytes, room);
    if (!larger) return 0;
    made->bytes = larger, made->room = room;
  }
  memcpy(made->bytes + made->used, bytes, count);
  made->used += count;
  return 1;
}

static void utf8_of(const uint8_t *from, uint32_t bytes, char *to) {
  for (uint32_t i = 0; i + 1 < bytes; i += 2) {
    unsigned c = (unsigned)from[i] << 8 | from[i + 1];
    if (c < 0x80) *to++ = (char)c;
    else if (c < 0x800) *to++ = (char)(0xc0 | c >> 6), *to++ = (char)(0x80 | (c & 0x3f));
    else *to++ = (char)(0xe0 | c >> 12), *to++ = (char)(0x80 | (c >> 6 & 0x3f)), *to++ = (char)(0x80 | (c & 0x3f));
  }
  *to = 0;
}

// The spaces at the ends are part of some texts, as a number goes next to them: they stay as in the French one.
static int is_space(const uint8_t *at) { return !at[0] && (at[1] == ' ' || at[1] == 0xa0); }

static int add_translated(Made *made, const char *text, const uint8_t *french, uint32_t bytes, int room) {
  uint32_t before = 0, after = 0, start = made->used, letters;
  uint8_t length[2] = {0, 0};
  while (before < bytes && is_space(french + before)) before += 2;
  while (after + before < bytes && is_space(french + bytes - after - 2)) after += 2;
  if (!add(made, length, 2) || !add(made, french, before)) return 0;
  letters = (before + after) / 2;
  for (const uint8_t *at = (const uint8_t *)text; *at;) {
    unsigned c = *at++;
    if (c >= 0xe0) { c = (c & 15) << 12; if (*at) c |= (*at++ & 0x3fu) << 6; if (*at) c |= *at++ & 0x3fu; }
    else if (c >= 0xc0) { c = (c & 31) << 6; if (*at) c |= *at++ & 0x3fu; }
    if (++letters >= (uint32_t)room) { log_line("language: too long, so it is cut: %.40s", text); break; }
    uint8_t letter[2] = {(uint8_t)(c >> 8), (uint8_t)c};
    if (!add(made, letter, 2)) return 0;
  }
  if (!add(made, french + bytes - after, after)) return 0;
  uint32_t size = made->used - start - 2;
  made->bytes[start] = (uint8_t)(size >> 8), made->bytes[start + 1] = (uint8_t)size;
  return 1;
}

// Makes the file again. What comes after the last record is not used, and stays.
static int make(int number, const uint8_t *from, uint32_t size, Made *made) {
  const File *file = &files[number];
  static char english[MOST_BYTES * 2];
  uint32_t at = (uint32_t)file->header, changed = 0, missing = 0;
  int count = file->header ? from[0] << 8 | from[1] : 2000;
  if (count >= 0x4000) count = from[0];  // One of them has the bytes of its count the other way around.
  if (!add(made, from, at)) return 0;
  for (int record = 0; record < count && at + 2 <= size; record++) {
    uint32_t starts[MOST_STRINGS], lengths[MOST_STRINGS];
    for (int i = 0; i < file->strings; i++) {
      if (at + 2 > size) return 0;
      lengths[i] = (uint32_t)from[at] << 8 | from[at + 1], starts[i] = at + 2;
      at += 2 + lengths[i];
      if (at > size || lengths[i] & 1 || lengths[i] > MOST_BYTES) return 0;
    }
    for (int i = 0; i < file->strings; i++) {
      const Pair *pair = 0;
      for (int p = 0; p < file->pair_count; p++) if ((started == LANGUAGE_JAPANESE ? JAPANESE : file->pairs[p].french) == i) pair = &file->pairs[p];
      uint32_t source = pair && started >= LANGUAGE_SPANISH ? (uint32_t)pair->english : (uint32_t)i;
      const char *translated = 0;
      if (pair && lengths[pair->english]) {
        utf8_of(from + starts[pair->english], lengths[pair->english], english);
        char *key = tidy(english);
        if (*key) { if ((translated = translate(number, record, key))) changed++; else missing++; }
      }
      if (translated ? !add_translated(made, translated, from + starts[i], lengths[i], pair->room) : !add(made, from + starts[source] - 2, lengths[source] + 2)) return 0;
    }
  }
  log_line("language: %s: %u texts changed, %u left in English", file->name, (unsigned)changed, (unsigned)missing);
  return add(made, from + at, size - at);
}

uint32_t language_file(const char *name, const uint8_t *from, uint32_t size, uint8_t **to) {
  int number = 0;
  if (started == LANGUAGE_ENGLISH || !from || size < 2 || size > MOST_SIZE) return 0;
  while (number < FILES && strcmp(files[number].name, name)) number++;
  if (number == FILES || (started < LANGUAGE_SPANISH && number != MENUS)) return 0;
  if (started >= LANGUAGE_SPANISH && !tables[number]) read_file(number);
  Made made = {0};
  if ((started >= LANGUAGE_SPANISH && !tables[number]) || !make(number, from, size, &made)) {
    log_line("language: %s is left as it was", name);
    return free(made.bytes), 0;
  }
  *to = made.bytes;
  return made.used;
}
