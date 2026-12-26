// The enemies beaten, in each tale, and what the game's own records say of them. Kept in bestiary.txt, beside the saves and the same for all of them.
#pragma once
#include <stdint.h>

enum { TALES = 13, ENEMY_NAME = 40, DROPS = 4 };
enum { STRONGLY = 0x80, ABSORBS = 0x40 };  // In weak and resists. The six lowest bits there are the elements.
typedef struct {
  char name[ENEMY_NAME], drops[DROPS][ENEMY_NAME];  // From the usual one to the rarest. The first is also what is stolen.
  int level, hp, exp, gil, hits, attack, defense, magic, magic_defense, slowest, fastest, boss, races, resists, weak, chance;
  int picture, palette, times;
} Enemy;

void bestiary_loaded(int tale, uint32_t enemies, uint32_t count, uint32_t items);  // The game's records.
void bestiary_beaten(uint32_t enemy);
void bestiary_save(void);   // If something changed.
void bestiary_frame(void);  // Saves some time after a change.

int bestiary_playing(void);
const char *bestiary_tale(int tale);
void bestiary_show(int tale);     // What those below are about.
int bestiary_rows(void);          // Names, as those called the same are together,
int bestiary_rows_known(void);    // and how many of them were beaten.
int bestiary_first(int row);      // Its first beaten one, counting only the beaten, or -1.
int bestiary_known(void);         // How many were, one by one.
int bestiary_enemy(int known, Enemy *out);  // One of them. Returns its row.
