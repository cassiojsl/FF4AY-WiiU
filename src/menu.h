// The port's own menu, made of the game's parts: pages of options, over the title or over the game's Settings.
#pragma once

enum { MENU_STAYS, MENU_CLOSED, MENU_ADJUST };  // The last: closed to go to the game's Adjust Screen.
void menu_open(int title);  // Whether it is at the title, where some lines are only of use.
int menu_is_open(void);
int menu_update(char *game);  // One frame. Says which of the three.
void menu_draw(char *game, int layer);
void menu_black(char *game, int layer);  // Only what is behind it.
