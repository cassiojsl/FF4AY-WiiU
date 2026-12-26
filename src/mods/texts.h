// The new descriptions, from the folder texts of the program itself (tools/make_texts.py).
#pragma once
#include <stdint.h>

typedef struct { char name[64], text[400]; int number; } Text;  // Number: which of those called the same, or -1.
typedef struct { Text *texts; int count; } Texts;
void texts_read(Texts *to, const char *path);  // In the game's letters. None if it can't be.
const char *texts_of(const Texts *texts, const char *name, int number);  // Or 0.
int texts_write(const Texts *texts, int table, uint32_t records, uint32_t count);  // In the records of the game. How many.
