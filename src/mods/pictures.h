// The pictures of enemies and characters, from the game's own files, for the pages of the menu.
#pragma once

enum { CHARACTERS_FROM = 200 };  // From there on, the characters.
// Centered in its place, at twice the size of the game's if it fits. In 480 lines. For this frame only.
void picture_show(char *game, int picture, int palette, int x, int y, int width, int height);
