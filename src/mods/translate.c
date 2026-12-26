// Where the game meets its translation. After ff4tay-recomp's hooks (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "mods/drawn.h"
#include "mods/dungeon.h"
#include "mods/language.h"
#include "mods/planet.h"
#include "mods/regs.h"

enum { WII_JAPANESE, WII_ENGLISH, WII_FRENCH = 3 };
typedef struct { uint8_t *at; uint32_t size; } Block;  // Of the game's memory, as it keeps them.
void g_fn_80011770(Block *made, uint32_t size);
void g_fn_800118B0(Block *freed);

// The language of the console, as the game asks for it. It is only in Japanese on a Japanese one, and in French on any other.
int g_SCGetLanguage(void) { return language_started() == LANGUAGE_JAPANESE ? WII_JAPANESE : WII_ENGLISH; }

int hook_language(Regs *g) {
  int language = language_started();
  return g->r[3] = language == LANGUAGE_ENGLISH ? WII_ENGLISH : language == LANGUAGE_JAPANESE ? WII_JAPANESE : WII_FRENCH, 0;
}
int hook_title_picture(Regs *g) { return (void)g, language_started() >= LANGUAGE_SPANISH; }

int hook_file(Regs *g) {
  uint8_t *made = 0, *more = 0;
  Block old = {(uint8_t *)g->r[3], g->r[4]}, block = {0, 0};
  uint32_t size = 0, with = old.size;
  if (!g->r[23]) {  // What we add comes first, so that it goes through the language as the rest.
    if (old.at) more = dungeon_file((const char *)g->r[22], old.at, &with);
    uint8_t *planet = old.at ? planet_file((const char *)g->r[22], more ? more : old.at, &with) : 0;
    if (planet) free(more), more = planet;
    size = language_file((const char *)g->r[22], more ? more : old.at, more ? with : old.size, &made);
    if (more && !size) made = more, size = with, more = 0;
    free(more);
  }
  if (!size && old.at && drawn_words_in((const char *)g->r[22]) && (made = malloc(old.size))) {  // Another, as the game may keep its own.
    memcpy(made, old.at, size = old.size);
    drawn_words((const char *)g->r[22], made, size);
  }
  if (size) g_fn_80011770(&block, size);
  if (block.at) memcpy(block.at, made, size), g_fn_800118B0(&old), g->r[3] = (uint32_t)block.at, g->r[4] = size;
  else if (size) log_line("language: no memory for %s", (const char *)g->r[22]);
  free(made);
  return 0;
}
