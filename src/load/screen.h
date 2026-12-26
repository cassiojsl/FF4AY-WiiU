// What the port itself has to say, before there is a game: words on both screens, and an answer from any controller.
#pragma once

enum { ANSWER_CLOSED = 0, ANSWER_A = 1, ANSWER_B = 2 };

void screen_show(const char *text);              // Lines are broken where they need to be.
int screen_ask(const char *text, int answers);   // Waits for one of the answers. ANSWER_CLOSED: the player closed the program.
int screen_alive(void);                          // Now and then during long work, by the first thread. 0 once the program has to end.
void screen_close(void);                         // Before the game draws.
