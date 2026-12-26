#include "menu.h"

#include <stdio.h>
#include <string.h>

#include "gx/target.h"
#include "log.h"
#include "mods/buttons.h"
#include "mods/catalog.h"
#include "mods/choices.h"
#include "mods/language.h"
#include "mods/relanguage.h"
#include "mods/words.h"
#include "options.h"
#include "os/settings.h"

// A step of 2 is 3 pixels of the screen: at odd places the letters come out blurred.
enum { WIDTH = 560, HEIGHT = 436, FIRST = 62, PITCH = 28, SEEN = 10, ABOUT = 372, MOST_DEEP = 4, QUIET = 30, PATIENCE = 300 };

// What the game works out from the shape of the screen when it starts. Everything else asks for these when it draws, but for what a map
// makes when it is loaded: fit_scene sees to that.
extern uint32_t g_lbl_802A966C, g_lbl_802A8D4C, g_lbl_802A9664;  // If it is wide, how wide a scene is, and where the TV's picture begins,
extern uint16_t g_lbl_801FB42C[];  // which with its width is also here.

typedef enum { MAIN, PICTURE, SOUND_PAGE, CONTROLS, GAMEPLAY, BATTLE, PLACES, EXTRAS, LANGUAGES, PAGES } PageId;
typedef enum { OPTION, PAGE, TONGUE, BUTTON, RESET, CATALOG, ADJUST, LEAVE } Kind;
typedef struct { Kind kind; int which; const char *name, *about; } Line;
typedef struct { const char *title; const Line *lines; int count; } Page;

#define CHOOSE(id) {OPTION, id, 0, 0}
#define GO(id, name, about) {PAGE, id, name, about}
#define PAGE_BACK {LEAVE, 0, "Back", ""}
static const Line main_page[] = {
  GO(PICTURE, "Picture", "Shape, filter and letters."),
  GO(SOUND_PAGE, "Sound", "The volume."),
  GO(CONTROLS, "Controls", "Which button does what."),
  GO(GAMEPLAY, "Gameplay", "Walking, random battles, the Quicksave and more."),
  GO(BATTLE, "Battle", "Changes to the battles. All are off in the original."),
  GO(PLACES, "Party and places", "The party setup, dungeons and music."),
  GO(EXTRAS, "Extras", "The bestiary, the Bands and the music."),
  GO(LANGUAGES, "Language", "Of the game and of this menu."),
  {ADJUST, 0, "Adjust Screen", "The size and place of the picture, for a TV that cuts it."},
  {LEAVE, 0, "Done", ""}};
static const Line picture_page[] = {CHOOSE(WIDESCREEN), CHOOSE(FILTER), CHOOSE(SATURATION), CHOOSE(PIXEL_FONT), CHOOSE(BATTLE_BAR), PAGE_BACK};
static const Line sound_page[] = {CHOOSE(VOLUME), PAGE_BACK};
#define DOES(id) {BUTTON, id, 0, 0}
static const Line controls_page[] = {DOES(BUTTON_A), DOES(BUTTON_B), DOES(BUTTON_X), DOES(BUTTON_Y), DOES(BUTTON_L), DOES(BUTTON_R), DOES(BUTTON_ZL), DOES(BUTTON_ZR), DOES(BUTTON_PLUS), DOES(BUTTON_MINUS),
                                       {RESET, 0, "Reset", "Every button as in the original."}, PAGE_BACK};
static const Line extras_page[] = {{CATALOG, TALES_LIST, "Bestiary", "The enemies you have beaten."}, {CATALOG, BANDS_LIST, "Bands", "Those your characters have learned."},
                                     {CATALOG, MUSIC_LIST, "Music", "Listen to the music of the game."}, PAGE_BACK};
static const Line gameplay_page[] = {CHOOSE(FAST_WALK), CHOOSE(ENCOUNTERS), CHOOSE(KEEP_QUICKSAVE), CHOOSE(HIDDEN_BANDS), CHOOSE(OPTIMIZE_EMPTIES), CHOOSE(DESCRIPTIONS), CHOOSE(SKIP_LOGOS), PAGE_BACK};
static const Line places_page[] = {CHOOSE(PARTY_MINUS), CHOOSE(PARTY_STATUS), CHOOSE(FALCON_PARTY), CHOOSE(CHALLENGE_PARTY), CHOOSE(CEODORE_DUNGEON), CHOOSE(NEW_DUNGEON), CHOOSE(BLUE_PLANET), CHOOSE(MINIMAP), CHOOSE(MAP_MUSIC), CHOOSE(RESUME_MUSIC), PAGE_BACK};
static const Line battle_page[] = {CHOOSE(AUTO_BATTLE), CHOOSE(ATB), CHOOSE(CTB), CHOOSE(FULL_EXP), CHOOSE(PIERCING_SIGHT), CHOOSE(ANALYZE), CHOOSE(BLUFF), CHOOSE(PAYBACK_WAVE),
                                   CHOOSE(PRESSURE), CHOOSE(ILLUSIONS), CHOOSE(BAND_COVER), PAGE_BACK};
static const Line languages_page[] = {  // The game draws Latin-1 here.
  {TONGUE, LANGUAGE_ENGLISH, "English", 0}, {TONGUE, LANGUAGE_FRENCH, "Fran\347ais", 0}, {TONGUE, LANGUAGE_JAPANESE, "Japanese", 0},
  {TONGUE, LANGUAGE_SPANISH, "Espa\361ol", 0}, {TONGUE, LANGUAGE_PORTUGUESE, "Portugu\352s", 0}, PAGE_BACK};
#define OF(title, lines) {title, lines, sizeof lines / sizeof *lines}
static const Page pages[PAGES] = {[MAIN] = OF("Options", main_page), [PICTURE] = OF("Picture", picture_page), [SOUND_PAGE] = OF("Sound", sound_page),
                                  [CONTROLS] = OF("Controls", controls_page), [GAMEPLAY] = OF("Gameplay", gameplay_page), [BATTLE] = OF("Battle", battle_page), [PLACES] = OF("Party and places", places_page), [EXTRAS] = OF("Extras", extras_page), [LANGUAGES] = OF("Language", languages_page)};

static int deep, at_title, quiet;  // How many pages are open, and for how many frames nothing has changed.
static int waits;  // For so many frames more, a button to be pressed.
static struct { PageId page; int at, first; } way[MOST_DEEP];

// Each language is named in itself, but where the letters are not there.
static const char *name_of(const Line *l) {
  if (l->kind == TONGUE) return language_started() == LANGUAGE_JAPANESE || l->which == LANGUAGE_JAPANESE ? said(choices[LANGUAGE].values[l->which]) : l->name;
  return said(l->kind == OPTION || l->kind == BUTTON ? choices[l->which].name : l->name);
}

static int is_there(const Line *l) { return l->kind != ADJUST || at_title; }

// The lines of a page that are of use here. Returns how many.
static int lines_of(PageId id, const Line **lines) {
  int count = 0;
  for (int i = 0; i < pages[id].count; i++) if (is_there(&pages[id].lines[i])) lines[count++] = &pages[id].lines[i];
  return count;
}

static void set_wide(char *game, int on) {
  uint32_t width = on ? 0x2ae : 0x29e;
  g_lbl_802A966C = on, g_lbl_802A8D4C = on ? 432 : 320;
  g_lbl_801FB42C[7] = width, g_lbl_801FB42C[5] = g_lbl_802A9664 = (720 - width) / 2;
  target_shape(on);
  if (!at_title) fit_scene(game + DRAWING);
}

static void change(char *game, ChoiceId id, int by, int around) {
  const Choice *c = &choices[id];
  int value = choice(id) + by * c->step;
  if (around) value = value > c->last ? c->first : value < c->first ? c->last : value;
  int before = choice(id);
  choice_set(id, value);
  if (choice(id) == before) return;
  quiet = 0;
  if (id == WIDESCREEN) set_wide(game, choice(id));
  if (id == PIXEL_FONT) font_again();
  if (id == DESCRIPTIONS) language_descriptions(game);
}

static void go(PageId id) {
  if (id == CONTROLS) buttons_as_they_are(1);
  way[deep].page = id, way[deep].at = way[deep].first = 0;
  deep++;
}

void menu_open(int title) {
  at_title = title, deep = 0, quiet = QUIET;
  go(MAIN);
  log_line("options: open");
}

int menu_is_open(void) { return deep; }

static const char *about_language(int language) {
  return choice(LANGUAGE) != language ? "Press A to choose it." : language_started() == language ? "The game is in it." : "Its files are not all there.";
}

static int leave(void) {
  buttons_as_they_are(0);
  if (--deep) return MENU_STAYS;
  choices_save();
  log_line("options: closed");
  return MENU_CLOSED;
}

int menu_update(char *game) {
  const Line *lines[32];
  uint32_t pressed = *(uint32_t *)(game + PRESSED), repeated = *(uint32_t *)(game + REPEATED);
  int count = lines_of(way[deep - 1].page, lines), *at = &way[deep - 1].at, result = MENU_STAYS;
  const Line *line = lines[*at];
  if (catalog_is_open()) return catalog_update(game, pressed, repeated), MENU_STAYS;
  if (waits) {
    int button = buttons_pressed();
    waits--;
    if (button < 0) return MENU_STAYS;
    buttons_set(line->which - FIRST_BUTTON, button);
    waits = quiet = 0;
    g_fn_80066B74(game + SOUND, 0);
    return MENU_STAYS;
  }
  if (quiet < QUIET && ++quiet == QUIET) choices_save();  // Not at each step of a long change: the card is slow.
  if (pressed & BACK || (pressed & OK && line->kind == LEAVE)) {
    result = leave();
  } else if (pressed & OK && line->kind == PAGE) {
    go(line->which);
  } else if (pressed & OK && line->kind == TONGUE) {
    choice_set(LANGUAGE, line->which), quiet = 0;
    language_change(game, at_title);
  } else if (pressed & OK && line->kind == BUTTON) {
    waits = PATIENCE, buttons_pressed();
  } else if (pressed & OK && line->kind == CATALOG) {
    catalog_open(line->which);
  } else if (pressed & OK && line->kind == RESET) {
    buttons_reset(), quiet = 0;
  } else if (pressed & OK && line->kind == ADJUST) {
    deep = 1, leave();
    result = MENU_ADJUST;
  } else if (line->kind == OPTION && (pressed & OK || repeated & SIDES)) {
    if (!choice_open(line->which)) return result;
    int numbers = !choices[line->which].values;
    if (numbers && !(repeated & SIDES)) return result;
    change(game, line->which, repeated & LEFT ? -1 : 1, !numbers);
  } else if (repeated & UP) {
    *at = (*at + count - 1) % count;
  } else if (repeated & DOWN) {
    *at = (*at + 1) % count;
  } else {
    return result;
  }
  g_fn_80066B74(game + SOUND, 0);
  return result;
}

void menu_black(char *game, int layer) {
  g_fn_80068EAC(game + DRAWING, 2, layer);
  g_fn_800686E4(game + DRAWING, 0, 0, g_fn_80019794(), 480, layer, BLACK);
  g_fn_80068EAC(game + DRAWING, 0, layer);
}

static void draw_value(char *drawing, const Choice *c, int value, int x, int y, int layer) {
  if (!choice_open(c - choices)) {
    g_fn_80067F60(drawing, said(c->values[0]), x, y, layer, GREY);
    return;
  }
  char number[16];
  if (c->values && !strcmp(c->values[0], "Off")) {  // Both are seen, as in the game's own.
    g_fn_80067F60(drawing, said(c->values[1]), x, y, layer, value == c->last ? WHITE : GREY);
    g_fn_80067F60(drawing, said(c->values[0]), x + 60, y, layer, value == c->last ? GREY : WHITE);
    return;
  }
  snprintf(number, sizeof number, "%d", value);
  g_fn_80067F60(drawing, c->values ? said(c->values[value - c->first]) : number, x, y, layer, WHITE);
}

void menu_draw(char *game, int layer) {
  const Line *lines[32];
  char *drawing = game + DRAWING;
  int left = g_fn_800198C4() + (g_fn_800197B4() - WIDTH) / 2, top = (480 - HEIGHT) / 2;
  int page = way[deep - 1].page, at = way[deep - 1].at, *first = &way[deep - 1].first, count = lines_of(page, lines);
  if (at < *first) *first = at;
  if (at >= *first + SEEN) *first = at - SEEN + 1;
  menu_black(game, layer);
  g_fn_80068EAC(drawing, 2, layer);
  g_fn_800438AC(game, left, top, WIDTH, HEIGHT, layer, -1);
  if (catalog_is_open()) {
    catalog_draw(game, left, top, WIDTH, layer);
    g_fn_80068EAC(drawing, 0, layer);
    return;
  }
  g_fn_80067A78(drawing, said(pages[page].title), left, top + 22, WIDTH, layer, WHITE);
  for (int i = *first; i < count && i < *first + SEEN; i++) {
    const Line *line = lines[i];
    int y = top + FIRST + (i - *first) * PITCH;
    g_fn_80067F60(drawing, name_of(line), left + 66, y, layer, line->kind == OPTION && !choice_open(line->which) ? GREY : WHITE);
    if (i == at) g_fn_80014AD8(game, left + 30, y + 3, layer, 0, 255);
    if (line->kind == OPTION) draw_value(drawing, &choices[line->which], choice(line->which), left + 370, y, layer);
    if (line->kind == BUTTON) g_fn_80067F60(drawing, waits && i == at ? "..." : said(choices[line->which].values[choice(line->which)]), left + 370, y, layer, WHITE);
    if (line->kind == TONGUE && choice(LANGUAGE) == line->which) g_fn_80067F60(drawing, said("Chosen"), left + 370, y, layer, WHITE);
  }
  if (*first) g_fn_80067A78(drawing, "...", left, top + FIRST - 18, WIDTH, layer, GREY);
  if (*first + SEEN < count) g_fn_80067A78(drawing, "...", left, top + FIRST + SEEN * PITCH - 12, WIDTH, layer, GREY);
  const Line *line = lines[at];
  char does[160];
  const char *about = waits ? "Press the button for it." : line->kind == OPTION ? choices[line->which].about : line->kind == TONGUE ? about_language(line->which) : line->about;
  if (line->kind == OPTION && !choice_open(line->which)) about = said("Only in widescreen.");
  if (line->kind == BUTTON && !waits) snprintf(does, sizeof does, said("The button that does what %s did in the original."), said(choices[line->which].name)), about = does;
  if (about && *about) g_fn_80067BD0(drawing, said(about), left + 30, top + ABOUT, layer, WHITE);
  g_fn_80068EAC(drawing, 0, layer);
}
