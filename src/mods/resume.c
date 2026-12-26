// Adapted from ff4tay-recomp's mods.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
//
// The game's tracks are sequences, which count their ticks and can run ahead without a sound up to one: the sound's thread does 768 ticks each
// time it wakes up. So the count is kept while the map is on, and given to the track once it starts again. A battle asks for its music and
// stops it in its own mode, so any change on the map itself is another music, and starts as usual.
#include "mods/resume.h"

#include "log.h"
#include "mods/choices.h"
#include "mods/regs.h"
#include "options.h"

enum { MODE = 0xa8, ON_WORLD = 2, ON_MAP, IN_BATTLE, FADING = 6 };  // Fading: from the map to a battle, with the music still on.
enum { MUSIC_ON = SOUND + 0x20, NONE = -1, MOST_SILENT = 600 };      // Frames on the map without music after a battle, as in a scene: then it is not the same any more.
enum { ACTIVE = 0x1e8, SKIP = 0x1f8, TICKS = 0x27c };               // In the sound; the player of sequences is at 0x100.
extern uint32_t g_lbl_801FB2FC;                                         // The sound of the music,
extern const uint32_t g_lbl_801FACE8[];                                 // and the functions of one that is a sequence.

void resume_frame(uint32_t game) {
  static int track = NONE, battle, silent, skipping;
  static uint32_t ticks;
  uint32_t mode = word(game + MODE), sound = 0;
  if (mode == IN_BATTLE) { battle = track >= 0, silent = 0; return; }
  if (mode != ON_MAP && mode != ON_WORLD && mode != FADING) { track = NONE, battle = 0; return; }
  int on = (int)word(game + MUSIC_ON);
  if (battle && on < 0 && ++silent < MOST_SILENT) return;
  if (on >= 0) sound = g_lbl_801FB2FC;
  if (!sound || word(sound) != (uint32_t)g_lbl_801FACE8 || !byte(sound + ACTIVE)) { track = NONE, battle = 0; return; }
  uint32_t now = word(sound + TICKS) + word(sound + SKIP);
  // If the battle had the same music, it never stopped, and is already further on.
  if (battle && on == track && now < ticks) {
    log_line("music: track %d was at %u, starts at %u", on, (unsigned)ticks, (unsigned)now);
    if (choice(RESUME_MUSIC)) put_word(sound + SKIP, word(sound + SKIP) + ticks - now), now = ticks, skipping = 1, log_line("music: goes on");
  }
  if (skipping && !word(sound + SKIP)) skipping = 0, log_line("music: at %u", (unsigned)now);
  track = on, ticks = now, battle = 0;
}
