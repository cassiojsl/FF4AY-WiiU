// Everything the player can choose, in one table: the menu (src/menu.c) shows it and ff4tay.ini keeps it.
#pragma once
#include <stddef.h>

typedef enum { LANGUAGE, WIDESCREEN, FILTER, SATURATION, PIXEL_FONT, BATTLE_BAR, VOLUME, FAST_WALK, ENCOUNTERS, KEEP_QUICKSAVE, HIDDEN_BANDS, SKIP_LOGOS,
  ATB, CTB, FULL_EXP, PIERCING_SIGHT, ANALYZE, BLUFF, PAYBACK_WAVE, PRESSURE, ILLUSIONS, OPTIMIZE_EMPTIES,
  AUTO_BATTLE, PARTY_MINUS, PARTY_STATUS, FALCON_PARTY, CHALLENGE_PARTY, CEODORE_DUNGEON, NEW_DUNGEON, MAP_MUSIC, MINIMAP, RESUME_MUSIC, BAND_COVER, BLUE_PLANET, DESCRIPTIONS,
  BUTTON_A, BUTTON_B, BUTTON_X, BUTTON_Y, BUTTON_L, BUTTON_R, BUTTON_ZL, BUTTON_ZR, BUTTON_PLUS, BUTTON_MINUS, CHOICES } ChoiceId;
enum { FIRST_BUTTON = BUTTON_A, LAST_BUTTON = BUTTON_MINUS };
enum { LANGUAGE_ENGLISH, LANGUAGE_FRENCH, LANGUAGE_JAPANESE, LANGUAGE_SPANISH, LANGUAGE_PORTUGUESE };  // The first three are the game's own.
enum { FILTER_SHARP, FILTER_BILINEAR, FILTER_SOFT, FILTER_SCANLINES, FILTER_TELEVISION };
enum { FONT_SMOOTH, FONT_PIXEL, FONT_CLASSIC };
enum { ENCOUNTERS_NONE, ENCOUNTERS_NORMAL, ENCOUNTERS_HIGH };

int choice_open(ChoiceId id);  // Can it be changed now? If not, it is as in the original, and what was chosen is kept for later.

typedef struct {
  const char *key, *name, *about;
  int first, last, step, start;
  const char *const *values;  // A name for each from the first on, or 0 for numbers.
} Choice;
extern const Choice choices[CHOICES];

int choice(ChoiceId id);
void choice_set(ChoiceId id, int value);  // Kept within what there is. The file is written by choices_save.
void choices_reset(void);                 // All as they start.
void choices_line(const char *line);      // One of the file. What it does not know, or is not a value, changes nothing.
size_t choices_text(char *text, size_t size);  // The whole file.

void choices_open(void);  // Reads the file, or makes it.
void choices_save(void);  // Writes it if something changed since.
