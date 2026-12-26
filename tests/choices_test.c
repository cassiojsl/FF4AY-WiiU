#include <string.h>
#include <whb/proc.h>

#include "log.h"
#include "mods/choices.h"

static int failed;
static void is(int line, int got, int want) { if (got != want) failed = 1, log_line("line %d: %d, not %d", line, got, want); }
#define IS(got, want) is(__LINE__, (int)(got), (int)(want))

int main(void) {
  static char text[16384], again[16384];
  WHBProcInit();
  log_open();
  choices_reset();
  for (int i = 0; i < CHOICES; i++) IS(choice(i), choices[i].start);
  IS(choice(BATTLE_BAR), 1), IS(choice(WIDESCREEN), 1);  // Extended, in widescreen.

  choices_line("bilinear=1\n"), IS(choice(FILTER), FILTER_BILINEAR);  // The older name of the filter.
  choices_line("filter=sharp\r\n"), IS(choice(FILTER), FILTER_SHARP);
  choices_line("filter=Smooth\n"), IS(choice(FILTER), FILTER_SHARP);  // Not one of the names: it stays as it was.
  choices_line(" filter = Bilinear \n"), IS(choice(FILTER), FILTER_BILINEAR);
  choices_line("bilinear=0\n"), IS(choice(FILTER), FILTER_BILINEAR);  // Off was the start, and says nothing.
  choices_line("widescreen=0\n"), IS(choice(WIDESCREEN), 0);
  static const char *const nonsense[] = {"widescreen=7\n", "widescreen=-1\n", "widescreen=\n", "widescreen\n", "=1\n", "\n", "# widescreen=1\n", "widescreen=1x\n",
                                         "unknown=1\n", "filter=purple\n", "a very long line without any sense at all that goes on and on for more than any key=1\n"};
  for (size_t i = 0; i < sizeof nonsense / sizeof *nonsense; i++) choices_line(nonsense[i]);
  IS(choice(WIDESCREEN), 0), IS(choice(FILTER), FILTER_BILINEAR);

  for (int i = 0; i < CHOICES; i++) {
    choice_set(i, 100000), IS(choice(i), choices[i].last);
    choice_set(i, -100000), IS(choice(i), choices[i].first);
  }
  for (int i = 0; i < CHOICES; i++) choice_set(i, choices[i].start == choices[i].last ? choices[i].first : choices[i].last);
  size_t size = choices_text(text, sizeof text);
  IS(size, strlen(text)), IS(size < sizeof text - 1, 1);
  choices_reset();
  for (char *line = strtok(strcpy(again, text), "\n"); line; line = strtok(0, "\n")) choices_line(line);
  for (int i = 0; i < CHOICES; i++) IS(choice(i), choices[i].start == choices[i].last ? choices[i].first : choices[i].last);
  IS(choices_text(again, 40) < 40, 1), IS(strlen(again) < 40, 1);

  log_line(failed ? "choices: failed" : "choices: ok");
  log_close();
  WHBProcShutdown();
  return 0;
}
