// What the tests ask of the mods while the game runs: the order "note" (src/script.h) writes it to the log and starts again.
#pragma once
#include <stdint.h>

typedef struct { uint32_t steps, battles, waiting, gauges, exp, shares, attacks; } Note;
extern Note note;
void note_write(void);
