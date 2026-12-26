// A file of the game made up, translated. See tests/test_language.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <whb/proc.h>

#include "log.h"
#include "mods/choices.h"
#include "mods/language.h"
#include "mods/language_files.h"

static int failed;
static void is(int line, int got, int want) { if (got != want) failed = 1, log_line("line %d: %d, not %d", line, got, want); }
#define IS(got, want) is(__LINE__, (int)(got), (int)(want))

static uint8_t file[4096];
static uint32_t size;
static void put(const char *text) {  // As the game has them: how many bytes, and UTF-16.
  uint32_t n = strlen(text);
  file[size++] = 0, file[size++] = (uint8_t)(2 * n);
  for (uint32_t i = 0; i < n; i++) file[size++] = 0, file[size++] = (uint8_t)text[i];
}

static int next(const uint8_t *from, uint32_t *at, const char *want) {  // In Latin-1.
  uint32_t n = (uint32_t)from[*at] << 8 | from[*at + 1], wanted = strlen(want);
  int same = n == 2 * wanted;
  for (uint32_t i = 0; same && i < wanted; i++) same = !from[*at + 2 + 2 * i] && from[*at + 3 + 2 * i] == (uint8_t)want[i];
  *at += 2 + n;
  return same;
}

static uint64_t print_of(const char *text) {
  uint64_t hash = 14695981039346656037ull;
  while (*text) hash = (hash ^ (uint8_t)*text++) * 1099511628211ull;
  return hash;
}

int main(void) {
  static char texts[4096];
  WHBProcInit();
  log_open();
  choices_reset(), choice_set(LANGUAGE, LANGUAGE_PORTUGUESE);
  language_open("/nowhere");
  IS(language_started(), LANGUAGE_ENGLISH);  // Its files are not there.
  uint8_t *made = 0;
  file[1] = 6, size = 2;  // Jobs: Japanese, English, French, six times. And a tail.
  static const char *const english[] = {"Yes", "%d Gil ", "Black\nMage", "Nobody", "Yes", "%s and <K>"};
  for (int i = 0; i < 6; i++) put("ja"), put(english[i]), put(i == 1 ? "%d gils " : "fr");
  memcpy(file + size, "tail", 4), size += 4;
  IS(language_file("wii_jobname.dat", file, size, &made), 0);
  int at = snprintf(texts, sizeof texts, "# A note\r\n\r\n[en #%016llx]\r\n[pt]\r\nSim\r\n\r\n", print_of("Yes"));
  at += snprintf(texts + at, sizeof texts - at, "[en 4 #%016llx]\n[pt]\nClaro\n\n", print_of("Yes"));
  at += snprintf(texts + at, sizeof texts - at, "[en #%016llx]\n[pt]\n%%d moedas\n\n[en #%016llx]\n[pt]\nMago \nnegro\n\n", print_of("%d Gil"), print_of("Black\nMage"));
  at += snprintf(texts + at, sizeof texts - at, "[en #%016llx]\n[pt]\n<K> e %%s\n", print_of("%s and <K>"));  // The other way around: not safe.
  language_begin(LANGUAGE_PORTUGUESE);
  language_texts(7, texts, (uint32_t)at);
  uint32_t length = language_file("wii_jobname.dat", file, size, &made), place = 2;
  IS(length > 0, 1);
  static const char *const wanted[] = {"Sim", "%d moedas ", "Mago\nnegro", "Nobody", "Claro", "%s and <K>"};
  for (int i = 0; length && i < 6; i++) IS(next(made, &place, "ja"), 1), IS(next(made, &place, english[i]), 1), IS(next(made, &place, wanted[i]), 1);
  IS(length - place, 4), IS(memcmp(made + place, "tail", 4), 0);
  free(made);
  IS(language_file("picture.tex", file, size, &made), 0);
  for (uint32_t cut = 2; cut < size - 4; cut += 7) {  // Damaged: refused or read, but never beyond its end.
    uint8_t *part = malloc(cut);
    memcpy(part, file, cut), made = 0;
    language_file("wii_jobname.dat", part, cut, &made);
    free(made), free(part);
  }
  log_line(failed ? "language: failed" : "language: ok");
  log_close();
  WHBProcShutdown();
  return 0;
}
