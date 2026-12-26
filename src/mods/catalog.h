// The pages of the menu for the bestiary, the Bands and the music.
#pragma once
#include <stdint.h>

typedef enum { NO_CATALOG, TALES_LIST, BANDS_LIST, MUSIC_LIST } Catalog;
void catalog_open(Catalog which);
int catalog_is_open(void);
void catalog_update(char *game, uint32_t pressed, uint32_t repeated);  // It closes by itself.
void catalog_draw(char *game, int left, int top, int width, int layer);  // Within the menu's window.
void catalog_frame(uint32_t game);  // Once a frame of the game, wherever it is.
