#include "mods/choices.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "log.h"

static const char *const off_on[] = {"Off", "On"};
static const char *const how_often[] = {"None", "Normal", "High"};
static const char *const languages[] = {"English", "French", "Japanese", "Spanish", "Portuguese"};
static const char *const filters[] = {"Sharp", "Bilinear", "Soft", "Scanlines", "CRT"};

static const char *const fonts[] = {"Smooth", "Pixel", "Classic"};
static const char *const bars[] = {"Original", "Extended"};
static const char *const buttons[] = {"A", "B", "X", "Y", "L", "R", "ZL", "ZR", "Plus", "Minus"};

#define BUTTON(key, name, start) {"button_" key, name, "The button that does what " name " did in the original.", 0, 9, 1, start, buttons}
#define SWITCH(key, name, about, start) {key, name, about, 0, 1, 1, start, off_on}
const Choice choices[CHOICES] = {
  [LANGUAGE] = {"language", "Language", "Of the game.", 0, 4, 1, LANGUAGE_ENGLISH, languages},
  [WIDESCREEN] = SWITCH("widescreen", "Widescreen", "Fill the screen, or show the original 4:3.", 1),
  [FILTER] = {"filter", "Filter", "How the picture is enlarged.", 0, 4, 1, FILTER_SHARP, filters},
  [SATURATION] = {"saturation", "Saturation", "How strong the colors are. 100 is the original.", 0, 200, 10, 100, 0},
  [PIXEL_FONT] = {"pixelfont", "Font", "The letters of all that is written.", 0, 2, 1, FONT_SMOOTH, fonts},
  [BATTLE_BAR] = {"battlebar", "Battle bar", "To the edges of the screen, or with the margin of the original.", 0, 1, 1, 1, bars},
  [VOLUME] = {"volume", "Volume", "How loud the music and the effects are.", 0, 100, 5, 100, 0},
  [FAST_WALK] = SWITCH("fastwalk", "Faster walking", "Always run in towns and caves. Hold B to walk. Pressing the left stick changes it too.", 1),
  [ENCOUNTERS] = {"encounters", "Random battles", "How often enemies appear. Those of the story always do. Pressing the right stick turns them off and on.", 0, 2, 1, ENCOUNTERS_NORMAL, how_often},
  [KEEP_QUICKSAVE] = SWITCH("keepquicksave", "Keep the Quicksave", "It stays after you load it.", 1),
  [HIDDEN_BANDS] = SWITCH("hiddenbands", "Hidden Bands", "Two Bands no one could learn can be learned in battle.", 1),
  [SKIP_LOGOS] = SWITCH("skiplogos", "Skip the logos", "Start straight at the title.", 0),
  [ATB] = SWITCH("atb", "Balanced turns", "Slow characters wait less for a turn, and fast ones more.", 0),
  [CTB] = SWITCH("ctb", "Time stops", "The gauges wait while you choose a command.", 0),
  [FULL_EXP] = SWITCH("fullexp", "Full EXP", "Everyone standing gets all the EXP, not a share.", 0),
  [PIERCING_SIGHT] = SWITCH("piercingsight", "Piercing Sight", "It works on bosses.", 0),
  [ANALYZE] = SWITCH("analyze", "Analyze", "It works on bosses, and shows their HP.", 0),
  [BLUFF] = SWITCH("bluff", "Bluff", "It works on bosses, and gives more Intellect.", 0),
  [PAYBACK_WAVE] = SWITCH("paybackwave", "Payback Wave", "It works on bosses.", 0),
  [PRESSURE] = SWITCH("pressure", "Pressure", "It can be used on all the enemies.", 0),
  [ILLUSIONS] = SWITCH("illusions", "Illusions", "It can be used on all the enemies.", 0),
  [OPTIMIZE_EMPTIES] = SWITCH("optimizeempties", "Optimize takes off", "Optimize takes everything off, and puts nothing on.", 0),
  [AUTO_BATTLE] = SWITCH("autobattle", "Auto battle", "Minus in a battle: everyone attacks by themselves, faster.", 1),
  [PARTY_MINUS] = SWITCH("partyminus", "Party with Minus", "Minus in towns and caves opens the party setup.", 0),
  [PARTY_STATUS] = SWITCH("partystatus", "Status in the setup", "Minus in the party setup shows the status.", 1),
  [FALCON_PARTY] = SWITCH("falconparty", "Party on the Falcon", "Its crew opens the party setup, in The Crystals.", 1),
  [CHALLENGE_PARTY] = SWITCH("challengeparty", "Challenge party", "Choose the party before a Challenge Dungeon.", 0),
  [CEODORE_DUNGEON] = SWITCH("ceodoredungeon", "Ceodore's dungeon", "His Challenge Dungeon, by a door in the Mist Cave.", 1),
  [NEW_DUNGEON] = SWITCH("newdungeon", "New dungeon", "In The Depths, B29. Choose it before you open the tale.", 0),
  [MAP_MUSIC] = SWITCH("mapmusic", "Music everywhere", "Places that are silent at times have music.", 0),
  [MINIMAP] = SWITCH("minimap", "Minimap", "In towns and caves, with how many chests are open.", 0),
  [RESUME_MUSIC] = SWITCH("resumemusic", "Music goes on", "After a battle, from where it was.", 0),
  [BAND_COVER] = SWITCH("bandcover", "Cover after a Band", "Those who cover an ally still do after a Band.", 0),
  [BLUE_PLANET] = SWITCH("blueplanet", "Back to the planet", "The Crystal of the Lunar Whale leads there. Choose it before you open The Crystals.", 0),
  [DESCRIPTIONS] = SWITCH("descriptions", "New descriptions", "What Bands and spells really do. Only in English.", 0),
  [BUTTON_A] = BUTTON("a", "A", 0),
  [BUTTON_B] = BUTTON("b", "B", 1),
  [BUTTON_X] = BUTTON("x", "X", 2),
  [BUTTON_Y] = BUTTON("y", "Y", 3),
  [BUTTON_L] = BUTTON("l", "L", 4),
  [BUTTON_R] = BUTTON("r", "R", 5),
  [BUTTON_ZL] = BUTTON("zl", "ZL", 6),
  [BUTTON_ZR] = BUTTON("zr", "ZR", 7),
  [BUTTON_PLUS] = BUTTON("plus", "Plus", 8),
  [BUTTON_MINUS] = BUTTON("minus", "Minus", 9),
};
static int now[CHOICES];

int choice(ChoiceId id) { return now[id]; }

int choice_open(ChoiceId id) { return id != BATTLE_BAR || now[WIDESCREEN]; }

void choices_reset(void) {
  for (int i = 0; i < CHOICES; i++) now[i] = choices[i].start;
}

static const char *shown(int id, char *number, size_t size) {
  if (choices[id].values) return choices[id].values[now[id] - choices[id].first];
  snprintf(number, size, "%d", now[id]);
  return number;
}

void choice_set(ChoiceId id, int value) {
  const Choice *c = &choices[id];
  char number[16];
  if (value < c->first) value = c->first;
  if (value > c->last) value = c->last;
  if (value == now[id]) return;
  now[id] = value;
  log_line("%s: %s", c->key, shown(id, number, sizeof number));
}

static int value_of(const Choice *c, const char *word, int *value) {
  for (int i = c->first; c->values && i <= c->last; i++) {
    if (!strcasecmp(word, c->values[i - c->first])) return *value = i, 1;
  }
  char *end;
  long number = strtol(word, &end, 10);
  if (end == word || *end || number < c->first || number > c->last || (number - c->first) % c->step) return 0;
  return *value = (int)number, 1;
}

void choices_line(const char *line) {
  char key[32], word[32];
  int value;
  if (sscanf(line, " %31[a-z_] = %31[^\r\n]", key, word) != 2) return;
  for (size_t n = strlen(word); n && word[n - 1] == ' ';) word[--n] = 0;
  if (!strcmp(key, "bilinear")) {  // An older name of the filter.
    if (!strcmp(word, "1")) now[FILTER] = FILTER_BILINEAR;
    return;
  }
  for (int i = 0; i < CHOICES; i++) {
    if (!strcmp(key, choices[i].key) && value_of(&choices[i], word, &value)) now[i] = value;
  }
}

size_t choices_text(char *text, size_t size) {
  size_t used = (size_t)snprintf(text, size, "# Also in the game: Options, at the title and in Settings.\n");
  for (int i = 0; i < CHOICES && used < size; i++) {
    const Choice *c = &choices[i];
    char number[16];
    used += (size_t)snprintf(text + used, size - used, "# %s ", c->about);
    if (c->values == off_on) {
      if (used < size) used += (size_t)snprintf(text + used, size - used, "1 or 0.\n%s=%d\n", c->key, now[i]);
      continue;
    }
    for (int v = c->first; c->values && v <= c->last && used < size; v++) used += (size_t)snprintf(text + used, size - used, "%s%s", v > c->first ? ", " : "", c->values[v - c->first]);
    if (!c->values && used < size) used += (size_t)snprintf(text + used, size - used, "%d to %d, by %d", c->first, c->last, c->step);
    if (used < size) used += (size_t)snprintf(text + used, size - used, ".\n%s=%s\n", c->key, shown(i, number, sizeof number));
  }
  return used < size ? used : size - 1;
}
