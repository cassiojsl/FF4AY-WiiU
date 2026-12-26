// The HOME menu: the system takes the screens for a while, and gives them back or closes the game.
#pragma once

void home_open(void);          // By the thread that runs WHBProc, after WHBProcInit.
void home_point(void);         // By the game's thread between two frames. Waits there while the screens are the system's.
void video_draw_point(void);   // By the same thread before it draws: waits there too if it was too busy to notice.
int home_late(void);           // Whether the system took the screens from a game too busy to notice: nothing may be drawn before home_point.
void home_leave(void);         // Back to the Wii U menu, soon. By any thread.
void home_tick(void);          // By the first thread, now and then: does what home_leave, or a test's script, asked for.
