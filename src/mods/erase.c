// Adapted from ff4tay-recomp's mods.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
//
// There are 30 slots, two to a file (save0.bin to save14.bin), and the game has them all in memory. One is empty if its first byte isn't 0x30.
// The game's own functions write the file and read the list again.
#include "mods/erase.h"

#include <stdio.h>
#include <string.h>

#include "log.h"
#include "mods/party.h"
#include "mods/regs.h"
#include "mods/words.h"
#include "options.h"

enum { SLOTS = 30, SLOT_BYTES = 0x3800, SLOTS_AT = 0x86498, FILE_AT = 0x86598 };                                  // The last two, pairs in the game: where, bytes.
enum { MARKED = 0xc, LIST_STATE = 0x1c, IN_LIST = 0x64, SLOT_SEEN = 0x1270, SEEN_BYTES = 0x28 };                // In the list.
enum { SYSTEM = 0x85b5c, SYSTEM_CHANGED = 0x85d5c, FINISHED = 0xd, TALES = 0x38, FINISHED_ONCE = 1, FINISHED_LAST = 2 };  // system.bin: two of its tables, a byte for each slot.
enum { WIDTH = 400, HEIGHT = 132, PITCH = 32, LAYER = 9, REFUSED = 0x7d, MOST = 96 };
static uint32_t asking;  // The list whose slot the question is about, or 0,
static int yes, seen;     // the hand on Yes, and whether the list was there since the last frame.

void g_fn_80011908(uint32_t *memory, uint32_t bytes);                    // Gets memory: where, bytes.
int g_fn_80016E10(uint32_t game, const char *name, uint32_t *memory);  // Writes a file of the saved games.
void g_fn_800553C4(uint32_t list);                                       // Reads the slots into the list.

static int used(uint32_t list) { return word(list + MARKED) < SLOTS && word(list + SLOT_SEEN + word(list + MARKED) * SEEN_BYTES); }

// The Crystals takes the party of each tale from the last game that finished it. If that is the one erased, another that finished the same
// tale takes its place.
static void forget(uint32_t list, uint32_t game, uint32_t slot) {
  uint32_t system = game + SYSTEM, finished = byte(system + FINISHED + slot), tale = byte(system + TALES + slot);
  put_byte(system + FINISHED + slot, 0), put_byte(system + TALES + slot, 0);
  for (uint32_t i = 0; (finished & FINISHED_LAST) && i < SLOTS; i++) {
    uint32_t other = byte(system + FINISHED + i);
    if (i == slot || !word(list + SLOT_SEEN + i * SEEN_BYTES) || byte(system + TALES + i) != tale || !(other & FINISHED_ONCE)) continue;
    put_byte(system + FINISHED + i, other | FINISHED_LAST);
    break;
  }
  put_word(game + SYSTEM_CHANGED, 1);  // The game writes system.bin.
}

static int erase(uint32_t list) {
  uint32_t game = word(list), slot = word(list + MARKED), first = slot & ~1u, *file = (uint32_t *)(game + FILE_AT);
  char name[16];
  if (!file[0]) g_fn_80011908(file, 2 * SLOT_BYTES);
  if (!file[0]) return 0;
  for (uint32_t i = 0; i < 2; i++) {
    uint32_t from = word(game + SLOTS_AT + 8 * (first + i));
    if (!from) return 0;
    if (first + i == slot) memset((char *)file[0] + i * SLOT_BYTES, 0, SLOT_BYTES);
    else memcpy((char *)file[0] + i * SLOT_BYTES, (const char *)from, SLOT_BYTES);
  }
  uint32_t memory[2] = {file[0], 2 * SLOT_BYTES};
  snprintf(name, sizeof name, "save%u.bin", (unsigned)(slot / 2) % 100);
  if (!g_fn_80016E10(game, name, memory)) return 0;
  memset((char *)word(game + SLOTS_AT + 8 * slot), 0, SLOT_BYTES);
  forget(list, game, slot);
  g_fn_800553C4(list);
  return 1;
}

// A step of either list (r30). While the question is there, the list waits.
int hook_list(Regs *g) {
  uint32_t list = g->r[30], game = word(list), pressed = word(game + PRESSED);
  char *sound = (char *)game + SOUND;
  if (word(list + LIST_STATE) != IN_LIST) return asking = 0;
  if (!asking) {
    if (!minus_pressed()) return 0;
    if (!used(list)) return g_fn_80066B74(sound, REFUSED), 0;
    asking = list, yes = 0, seen = 1;
    g_fn_80066B74(sound, 0);
    return 1;
  }
  seen = 1;
  if (pressed & (UP | DOWN)) yes = !yes;
  else if (pressed & BACK || (pressed & OK && !yes)) asking = 0;
  else if (pressed & OK) {
    int done = erase(list);
    asking = 0;
    log_line(done ? "erase: slot %u erased" : "erase: slot %u could not be erased", (unsigned)word(list + MARKED) + 1);
    if (!done) return g_fn_80066B74(sound, REFUSED), 1;
  } else return 1;
  g_fn_80066B74(sound, 0);
  return 1;
}

void erase_frame(uint32_t at) {
  char *game = (char *)at, *drawing = game + DRAWING;
  if (!asking) return;
  if (!seen) { asking = 0; return; }  // The list has closed.
  seen = 0;
  int left = (g_fn_80019794() - WIDTH) / 2, top = (480 - HEIGHT) / 2;
  g_fn_80068EAC(drawing, 2, LAYER);
  g_fn_800438AC(game, left, top, WIDTH, HEIGHT, LAYER, WHITE);
  g_fn_80067A78(drawing, said("Erase this saved game?"), left, top + 18, WIDTH, LAYER, WHITE);
  for (int i = 0; i < 2; i++) g_fn_80067F60(drawing, said(i ? "Yes" : "No"), left + 170, top + 54 + i * PITCH, LAYER, WHITE);
  g_fn_80014AD8(game, left + 134, top + 57 + yes * PITCH, LAYER, 0, 255);
  g_fn_80068EAC(drawing, 0, LAYER);
}

// The title over the list (r3).
int hook_list_title(Regs *g) {
  static char title[2 * MOST];
  snprintf(title, sizeof title, "%.90s  (%.90s)", (const char *)g->r[3], said("Minus: erase"));
  g->r[3] = (uint32_t)title;
  return 0;
}
