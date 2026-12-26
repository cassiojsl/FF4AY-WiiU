#include "load/start.h"

#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <coreinit/userconfig.h>
#include <dirent.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <whb/sdcard.h>

#include "cnt/content.h"
#include "load/fill.h"
#include "load/key.h"
#include "load/lz.h"
#include "load/screen.h"
#include "load/wad.h"
#include "log.h"
#include "mods/language.h"
#include "save/folder.h"
#include "save/import.h"
#include "script.h"

enum { PROGRAM = 1, MOST = 16, NAME = 128, STACK = 0x20000 };  // PROGRAM: the content with the game's, compressed.

typedef struct {
  char name[NAME];
  Wad *wad;
  uint64_t title;
  int damaged;
  long size, time;
} Found;
static char folder[128];
static Found found[MOST];
static int count;

static void path_of(char out[256], const char *name) { snprintf(out, 256, "%s/%s", folder, name); }

static int find(void) {
  DIR *list = opendir(folder);
  struct dirent *entry;
  if (!list) return 0;
  while (count < MOST && (entry = readdir(list))) {
    char path[256];
    const char *dot = strrchr(entry->d_name, '.'), *why;
    struct stat about;
    if (!dot || strcasecmp(dot, ".wad") || *entry->d_name == '.' || strlen(entry->d_name) >= NAME) continue;
    Found *f = &found[count++];
    *f = (Found){0};
    strcpy(f->name, entry->d_name), path_of(path, f->name);
    if (!stat(path, &about)) f->size = about.st_size, f->time = (long)about.st_mtime;
    f->wad = wad_open(path, &f->title, &why), f->damaged = !f->wad;
    if (f->wad) log_line("%s: %016llx", f->name, (unsigned long long)wad_title(f->wad));
    else log_line("%s: %s", f->name, why);
  }
  closedir(list);
  return 1;
}

// A WAD is looked at as a whole once. checked.txt has those that were fine, with their size and time.
static int was_checked(const Found *f) {
  char path[256], line[NAME + 64], mine[NAME + 64];
  int is = 0;
  path_of(path, "checked.txt"), snprintf(mine, sizeof mine, "%ld %ld %s\n", f->size, f->time, f->name);
  FILE *file = fopen(path, "r");
  while (file && !is && fgets(line, sizeof line, file)) is = !strcmp(line, mine);
  if (file) fclose(file);
  return is;
}

enum { LANGUAGES = 10 };  // As the console numbers them.
// What the console is set to, not the game: 0 Japanese, 1 English, 2 French, 3 German, 4 Italian, 5 Spanish, 9 Portuguese, and others.
static uint32_t console_language(void) {
  static uint32_t language __attribute__((aligned(64)));
  static UCSysConfig asked __attribute__((aligned(64)));
  if (script_console() >= 0) return script_console();
  language = 1;
  asked = (UCSysConfig){.name = "cafe.language", .dataType = UC_DATATYPE_UNSIGNED_INT, .dataSize = sizeof language, .data = &language};
  UCHandle handle = UCOpen();
  if (handle < 0) return 1;
  int failed = UCReadSysConfig(handle, 1, &asked);
  UCClose(handle);
  return failed ? 1 : language;
}

// English, 1, for the languages that are not there.
static const char *in_language(const char *const texts[LANGUAGES]) {
  uint32_t language = console_language();
  log_line("the console's language: %lu", (unsigned long)language);
  return language < LANGUAGES && texts[language] ? texts[language] : texts[1];
}

static int whole(Found *f) {
  if (f->damaged) return 0;
  if (was_checked(f)) return 1;
  static const char *const checking[LANGUAGES] = {  // In the letters' own numbers, Latin-1.
    [1] = "Checking the copy of the game. This is done only once.",
    [2] = "V\351rification de la copie du jeu. Cette op\351ration n'a lieu qu'une seule fois.",
    [3] = "Die Kopie des Spiels wird \374berpr\374ft. Dies geschieht nur einmal.",
    [4] = "Verifica della copia del gioco. Viene eseguita una sola volta.",
    [5] = "Comprobando la copia del juego. Esto se hace una sola vez.",
    [9] = "Verificando a c\363pia do jogo. Isto \351 feito apenas uma vez.",
  };
  screen_show(in_language(checking));
  for (uint32_t i = 0; i < wad_count(f->wad); i++) {
    if (!screen_alive()) return 0;
    if (!wad_check(f->wad, wad_index(f->wad, i))) {
      log_line("%s: content %lu is damaged", f->name, (unsigned long)wad_index(f->wad, i));
      f->damaged = 1;
      return 0;
    }
  }
  char path[256];
  path_of(path, "checked.txt");
  FILE *file = fopen(path, "a");
  if (file) fprintf(file, "%ld %ld %s\n", f->size, f->time, f->name), fclose(file);
  return 1;
}

typedef struct { int which, ok; volatile int done, stop; uint8_t *key; } Fetch;
static int fetch_thread(int argc, void *argv) {
  (void)argc;
  Fetch *fetch = argv;
  fetch->ok = key_fetch(folder, fetch->which, fetch->key, &fetch->stop), fetch->done = 1;
  return 0;
}

// In a thread of its own, so that the HOME menu opens meanwhile.
static int fetch(int which, uint8_t key[16]) {
  static OSThread thread;
  static uint8_t stack[STACK] __attribute__((aligned(32)));
  static Fetch work;
  work = (Fetch){which, 0, 0, 0, key};
  screen_show("Getting the key...");
  if (!OSCreateThread(&thread, fetch_thread, 0, &work, stack + STACK, STACK, 17, OS_THREAD_ATTRIB_AFFINITY_ANY)) return 0;
  OSResumeThread(&thread);
  while (!work.done) work.stop = !screen_alive(), OSSleepTicks(OSMillisecondsToTicks(16));
  OSJoinThread(&thread, 0);
  return work.ok;
}

static int get_key(int which, const char *ask, const char *failed, int answers, uint8_t key[16]) {
  if (key_find(folder, which, key)) return 1;
  for (const char *text = ask;; text = failed) {
    if (screen_ask(text, answers) != ANSWER_A) return 0;
    if (fetch(which, key)) return 1;
  }
}

static Found *take(uint64_t title, const uint8_t key[16]) {
  for (Found *f = found; f < found + count; f++) {
    if (f->wad && wad_title(f->wad) == title && wad_unlock(f->wad, key) && whole(f)) return f;
  }
  return 0;
}

static const char *damaged(uint64_t title) {
  for (Found *f = found; f < found + count; f++) {
    if (f->damaged && f->title == title) return f->name;
  }
  for (Found *f = found; title == TITLE_GAME && f < found + count; f++) {
    if (f->damaged && !f->title) return f->name;  // It may be the one.
  }
  return 0;
}

static int refuse(const char *format, const char *name) {
  char text[512];
  snprintf(text, sizeof text, format, name);
  strncat(text, "\n\nPress HOME to close.", sizeof text - strlen(text) - 1);
  screen_ask(text, 0);
  return 0;
}

// Of a Wii, on the card where the Wii puts it or beside the port, while there is none of the port's. 0 if the program has to end.
static int take_save(void) {
  char path[256];
  const char *card = WHBGetSdCardMountPath(), *why;
  struct stat about;
  uint8_t key[16];
  if (!save_open() || !import_wanted()) return 1;
  path_of(path, "data.bin");
  if (stat(path, &about)) snprintf(path, sizeof path, "%s/private/wii/title/WF4E/data.bin", card ? card : "");
  int done = 0;
  if (!stat(path, &about) && get_key(KEY_SD, "There is a save of a Wii on the SD card. The Wii's SD key is needed to open it.\n\n"
                                     "Press A to get it from the Dolphin project's page.\nPress B to start without the save.",
                                     "Could not get the key. Check the connection.\n\nPress A to try again.\nPress B to start without the save.", ANSWER_A | ANSWER_B, key)) {
    done = import_wii_save(path, key, &why);
    memset(key, 0, sizeof key);
    if (done == IMPORT_HALF) return refuse("The SD card failed while the save of the Wii was being copied. It will be copied again the next time.%s", "");
    if (!done) {
      char text[512];
      snprintf(text, sizeof text, "The save of the Wii could not be copied: %s.\n\nPress A to start without it.", why);
      screen_ask(text, ANSWER_A);
    }
  }
  if (!screen_alive()) return 0;  // Asked again next time.
  if (!done) import_drop();
  return 1;
}

// Without the game's WAD there are no Japanese letters, so that is told in English too.
static int nothing_here(void) {
  static const char *const texts[LANGUAGES] = {  // In the letters' own numbers, Latin-1.
    [1] = "The game's WAD was not found.\n\nCopy to the folder sd:/wiiu/apps/ff4tay:\n- Final Fantasy IV: The After Years (USA version)\n- Downloadable content (DLC), USA version - optional\n\nPress HOME to exit.",
    [2] = "Le WAD du jeu est introuvable.\n\nCopiez dans le dossier sd:/wiiu/apps/ff4tay :\n- Final Fantasy IV: The After Years (version USA)\n- Contenu additionnel (DLC), version USA - facultatif\n\nAppuyez sur HOME pour quitter.",
    [3] = "Das WAD des Spiels wurde nicht gefunden.\n\nKopieren Sie in den Ordner sd:/wiiu/apps/ff4tay:\n- Final Fantasy IV: The After Years (USA-Version)\n- Zusatzinhalte (DLC), USA-Version - optional\n\nDr\374cken Sie HOME zum Beenden.",
    [4] = "Il WAD del gioco non \350 stato trovato.\n\nCopiare nella cartella sd:/wiiu/apps/ff4tay:\n- Final Fantasy IV: The After Years (versione USA)\n- Contenuto aggiuntivo (DLC), versione USA - facoltativo\n\nPremere HOME per uscire.",
    [5] = "No se ha encontrado el WAD del juego.\n\nCopie en la carpeta sd:/wiiu/apps/ff4tay:\n- Final Fantasy IV: The After Years (versi\363n USA)\n- Contenido adicional (DLC), versi\363n USA - opcional\n\nPulse HOME para salir.",
    [9] = "O WAD do jogo n\343o foi encontrado.\n\nCopie para a pasta sd:/wiiu/apps/ff4tay:\n- Final Fantasy IV: The After Years (vers\343o USA)\n- Conte\372do adicional (DLC), vers\343o USA - opcional\n\nPressione HOME para sair.",
  };
  screen_ask(in_language(texts), 0);
  return 0;
}

static int with_game(void) {
  uint8_t key[16];
  int here = 0, others = 0, other_dlc = 0;
  for (Found *f = found; f < found + count; f++) {
    uint64_t title = f->wad ? wad_title(f->wad) : 0;
    other_dlc += title >> 8 == TITLE_DLC >> 8 && title != TITLE_DLC;
    here += title == TITLE_GAME, others += title != TITLE_GAME && (title >> 8 == TITLE_GAME >> 8 || title >> 8 == TITLE_DLC >> 8) && title != TITLE_DLC;
  }
  if (!here && damaged(TITLE_GAME)) return refuse("The WAD is damaged: %s. Copy it again.", damaged(TITLE_GAME));
  if (!here && others) return refuse("This WAD is not the American version (WF4E) this port is made for.%s", "");
  if (!here) return nothing_here();
  if (!get_key(KEY_COMMON, "The Wii common key is missing.\n\nPress A to get it from the Dolphin project's page, or put it in common-key.bin.",
               "Could not get the key. Check the connection, or put it in common-key.bin.\n\nPress A to try again.", ANSWER_A, key)) return 0;
  Found *game = take(TITLE_GAME, key);
  if (!game) return screen_alive() ? refuse("The WAD is damaged: %s. Copy it again.", damaged(TITLE_GAME)) : 0;
  content_use(TITLE_GAME, game->wad);
  Found *dlc = take(TITLE_DLC, key);
  memset(key, 0, sizeof key);
  if (dlc) content_use(TITLE_DLC, dlc->wad);
  else if (damaged(TITLE_DLC) || other_dlc) {
    char text[512];
    if (damaged(TITLE_DLC)) snprintf(text, sizeof text, "The WAD of the DLC is damaged: %s. Copy it again.\n\nPress A to play without it.", damaged(TITLE_DLC));
    else snprintf(text, sizeof text, "The WAD of the DLC is not the American version (WF4E), like the game.\n\nPress A to play without it.");
    if (screen_ask(text, ANSWER_A) != ANSWER_A) return 0;
  }
  if (!screen_alive() || !take_save()) return 0;
  uint32_t size = 0;
  int32_t packed_size = wad_size(game->wad, PROGRAM);
  uint8_t *packed = packed_size > 0 ? malloc(packed_size) : 0, *dol = 0;
  if (packed && wad_read(game->wad, PROGRAM, 0, packed, packed_size) == packed_size) dol = lz_decompress(packed, packed_size, &size);
  const char *why = dol ? fill(dol, size) : "the program could not be read";
  free(packed), free(dol);
  if (!why) return 1;
  if (why == fill_other) return refuse("This is not the copy of the game this port is made for: the American version (WF4E), as it was sold.%s", "");
  log_line("panic: %s", why);
  return refuse("The game could not be started: %s.", why);
}

int start(void) {
  const char *card = WHBGetSdCardMountPath(), *asked = script_folder();
  snprintf(folder, sizeof folder, "%s/%s", card ? card : "", asked ? asked : "wiiu/apps/ff4tay");
  find();
  int ok = with_game();
  for (Found *f = found; f < found + count; f++) {
    if (f->wad && content_wad(TITLE_GAME) != f->wad && content_wad(TITLE_DLC) != f->wad) wad_close(f->wad), f->wad = 0;
  }
  screen_close();
  language_open("fs:/vol/content");
  return ok;
}
