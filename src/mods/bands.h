// The Bands someone has learned, and what the game's own records say of them. Kept in bands.txt, beside the saves and the same for all of them.
#pragma once
#include <stdint.h>

enum { BAND_MEMBERS = 5, BAND_LETTERS = 64, FROM_STORY = 1, ULTIMATE = 0x20, ON_ALLIES = 2, ON_ENEMY = 4, ON_ENEMIES = 8 };
typedef struct {
  char name[BAND_LETTERS + 1], text[2 * BAND_LETTERS + 1];
  const char *effect;                        // What it really does, or 0.
  int mp, charge, flags, targets, members;   // The MP of each member. The charge in sixteenths.
  struct { const char *name; char command[49]; int picture, palette; } member[BAND_MEMBERS];
} Band;

void bands_loaded(uint32_t records, int count);  // The game's records of them, and of the commands of a battle.
void bands_moved(uint32_t from, uint32_t to);  // Either of the two.
void bands_commands_loaded(uint32_t records, int count);
void bands_look(uint32_t game);  // Once a frame.
int bands_rows(void);            // Without those that can't be learned, unless someone has or the choice allows it.
int bands_known(void);
int bands_of(int row, Band *out);  // Whether it is known. If not, nothing is written.
