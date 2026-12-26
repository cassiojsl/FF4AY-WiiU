// The game keeps its texts in tables, in its three languages at once, read as it starts and as a tale is opened. Here they are read again, now with
// other texts in place of the French ones (language.c), into the very places where they are: whatever points at a table stays right.
#include "mods/relanguage.h"

#include <coreinit/time.h>
#include <string.h>

#include "log.h"
#include "mods/bands.h"
#include "mods/choices.h"
#include "mods/language.h"
#include "mods/regs.h"

int g_fn_8003F1B0(char *game, const char *name, uint32_t *count);  // What the menus say.
int g_fn_8003F578(char *game), g_fn_8003FB84(char *game), g_fn_8003FEB8(char *game), g_fn_800401EC(char *game);  // Tales, characters, jobs, places.
int g_fn_8003CBF0(char *game), g_fn_8003E484(char *game), g_fn_8003DB40(char *game), g_fn_8003C858(char *game);  // Items, spells, enemies, what is said.
int g_fn_8007B10C(char *battle), g_fn_8007A6A0(char *battle), g_fn_8007A920(char *battle), g_fn_8007AE34(char *battle);  // Two of battles, commands, Bands.
int g_fn_80011C38(void *block);  // Frees.
void g_fn_80019324(int language);
void g_fn_8001A2DC(int heap);
void g_fn_80063D7C(char *pictures, const char *name, int slot);
extern char g_lbl_801BA540[];
extern uint8_t g_lbl_802A9674;  // The language of the console, asked for once, as the game starts. It goes back to it at times.

enum { BATTLE = 0x7dc48, PICTURES = 0x65c7c, TITLE_SLOT = 8, MOON_SLOT = 11, BATTLE_SLOT = 14, MOST_LISTS = 6 };
enum { WII_JAPANESE, WII_ENGLISH, WII_FRENCH = 3 };

static int menus(char *game) { return g_fn_8003F1B0(game, g_lbl_801BA540, (uint32_t *)(game + 0x85b30)); }
static int battle_words(char *game) { return g_fn_8007B10C(game + BATTLE); }
static int battle_said(char *game) { return g_fn_8007A6A0(game + BATTLE); }
static int commands(char *game) { return g_fn_8007A920(game + BATTLE); }
static int bands(char *game) { return g_fn_8007AE34(game + BATTLE); }

// Lists of texts, each with memory of its own: where the game has the lists, and how many texts are in each.
static const struct { int (*read)(char *game); uint32_t lists[MOST_LISTS], count; } worded[] = {
    {menus, {0x85b34, 0x85b38, 0x85b3c}, 0x85b30},
    {g_fn_8003F578, {0x85b44, 0x85b48, 0x85b4c, 0x85b50, 0x85b54, 0x85b58}, 0x85b40},
    {g_fn_8003FB84, {0x1b2b0, 0x1b2b4, 0x1b2b8}, 0x1b2bc},
    {g_fn_8003FEB8, {0x1b284, 0x1b288, 0x1b28c}, 0x1b290},
    {g_fn_800401EC, {0x1b294, 0x1b298, 0x1b29c, 0x1b2a0, 0x1b2a4, 0x1b2a8}, 0x1b2ac},
    {battle_words, {BATTLE + 0xc, BATTLE + 0x10, BATTLE + 0x14}, BATTLE + 0x18},
};
enum { WORDED = sizeof worded / sizeof *worded };

// Records with the texts within. Without a count there are always as many.
static const struct { int (*read)(char *game); uint32_t records, count, bytes; } tables[] = {
    {g_fn_8003CBF0, 0x1d5d4, 0, 0x6a000},
    {g_fn_8003E484, 0x1d5e0, 0x1d5e4, 0x346},
    {battle_said, BATTLE + 0x20, BATTLE + 0x24, 0x300},
    {commands, BATTLE + 0x2b8, BATTLE + 0x2b4, 0x224},
    {bands, BATTLE + 0x2c0, BATTLE + 0x2bc, 0x274},
};
enum { TABLES = sizeof tables / sizeof *tables };

// Those taken out the last time. Until the next something may still show one.
static struct { char **texts; uint32_t count; } old[WORDED][MOST_LISTS];

static void free_old(int which, int list) {
  char **texts = old[which][list].texts;
  if (!texts) return;
  for (uint32_t i = 0; i < old[which][list].count; i++) if (texts[i]) g_fn_80011C38(texts[i]);
  g_fn_80011C38(texts);
  old[which][list].texts = 0;
}

static int again_words(char *game, int which) {
  uint32_t *places[MOST_LISTS], count = word((uint32_t)game + worded[which].count);
  char **before[MOST_LISTS];
  int lists = 0;
  for (; lists < MOST_LISTS && worded[which].lists[lists]; lists++) {
    places[lists] = (uint32_t *)(game + worded[which].lists[lists]), before[lists] = (char **)*places[lists];
    if (!before[lists]) return 0;
  }
  for (int i = 0; i < lists; i++) free_old(which, i), *places[i] = 0;
  int right = worded[which].read(game) && word((uint32_t)game + worded[which].count) == count;
  for (int i = 0; i < lists; i++) right = right && *places[i];
  for (int i = 0; i < lists; i++) {
    char **now = (char **)*places[i];
    for (uint32_t n = 0; right && n < count; n++) {
      char *text = now[n];
      if (text) now[n] = before[i][n], before[i][n] = text;  // Without memory for one, the old one stays.
    }
    if (right) old[which][i].texts = now, old[which][i].count = count;
    *places[i] = (uint32_t)before[i];
  }
  put_word((uint32_t)game + worded[which].count, count);
  return right;
}

static int again_table(char *game, int which) {
  uint32_t *place = (uint32_t *)(game + tables[which].records), before = *place;
  uint32_t count_at = (uint32_t)game + tables[which].count, count = tables[which].count ? word(count_at) : 1;
  if (!before) return 0;
  *place = 0;
  int right = tables[which].read(game) && *place && (!tables[which].count || word(count_at) == count);
  uint32_t now = *place;
  if (right) memcpy((void *)before, (const void *)now, count * tables[which].bytes);
  if (now) g_fn_80011C38((void *)now);
  *place = before;
  if (tables[which].count) put_word(count_at, count);
  bands_moved(now, before);
  return right;
}

static void tell(int all, int right) { log_line("language: %d of %d tables read again", right, all); }

void language_descriptions(char *game) {
  int right = 0, all = 0;
  for (int i = 0; i < TABLES; i++) if (tables[i].read == g_fn_8003E484 || tables[i].read == commands || tables[i].read == bands) all++, right += again_table(game, i);
  tell(all, right);
}

void language_change(char *game, int at_title) {
  int before = language_started(), right = 0, all = 1;
  OSTime start = OSGetTime();
  language_again();
  int now = language_started();
  // The menus change in all of them, for the name of our own line. The rest only where the French is not the game's own.
  right += now == before || again_words(game, 0);
  if (now != before && (before >= LANGUAGE_SPANISH || now >= LANGUAGE_SPANISH)) {
    for (int i = 1; i < WORDED; i++) all++, right += again_words(game, i);
    for (int i = 0; i < TABLES; i++) all++, right += again_table(game, i);
    all += 2, right += g_fn_8003DB40(game) != 0, right += g_fn_8003C858(game) != 0;  // These two are made in place already.
  }
  int wii = now == LANGUAGE_ENGLISH ? WII_ENGLISH : now == LANGUAGE_JAPANESE ? WII_JAPANESE : WII_FRENCH;
  g_lbl_802A9674 = now == LANGUAGE_JAPANESE ? WII_JAPANESE : WII_ENGLISH;
  g_fn_80019324(wii);  // Also if it is the same: the game has a line of its own in Settings, which goes from one of its three to the next.
  // The pictures with words. The title only while it is there.
  g_fn_8001A2DC(1);
  g_fn_80063D7C(game + PICTURES, g_lbl_801BA540 + 0xa1, MOON_SLOT);
  g_fn_80063D7C(game + PICTURES, g_lbl_801BA540 + 0xad, BATTLE_SLOT);
  if (at_title) {  // Its picture. That of the French has a subtitle in French, and is of no use for the others.
    g_fn_80063D7C(game + PICTURES, g_lbl_801BA540 + (now == LANGUAGE_JAPANESE ? 0xd6 : now == LANGUAGE_FRENCH ? 0xe9 : 0xfc), TITLE_SLOT);
  }
  g_fn_8001A2DC(-1);
  tell(all, right);
  log_line("language: now %s, in %d ms", choices[LANGUAGE].values[now], (int)OSTicksToMilliseconds(OSGetTime() - start));
}
