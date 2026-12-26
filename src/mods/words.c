#include "mods/words.h"

#include <string.h>

#include "mods/language.h"

extern const char *const words[][5];  // In the order of the languages, English first: tools/words.py.
extern const int word_count;

const char *said(const char *english) {
  // In English too, as a long line is broken there.
  for (int i = 0; i < word_count; i++) if (!strcmp(words[i][0], english)) return words[i][language_started()];
  return english;
}
