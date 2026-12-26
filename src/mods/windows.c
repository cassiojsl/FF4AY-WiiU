// The windows at the bottom of a battle, taken to the edges of the picture. The game leaves a margin there, for the televisions that did not
// show it all, and the background, which ends where the windows begin, was seen to be cut. The game works out where everything in them goes
// from the margin, the width between the margins, the height of the picture and a few columns: with others, all of it is spread over the
// room there is. Only in widescreen.
#include "choices.h"
#include "regs.h"

enum { TOP = 302, HEIGHT = 160, BOTTOM = 480, WIDTH = 854 };
enum { BELOW = 0x94 };  // From the top of a window to its lower arrow.
enum { MARGIN = 12, LOWER = 8, TALL = 493 };  // The new margin; how much lower what is written is, and the height of a picture for which it is so.

// The columns of the party's window, in widescreen: where it begins, and from the name to the HP, to the MP and to the gauge, which fills the rest.
extern float g_lbl_802AA4D4, g_lbl_802AA4E4, g_lbl_802AA4EC, g_lbl_802AA4F4;
extern float g_lbl_802AA488;  // Where the window of commands is. The new one ends where the enemies' does.

static int is_extended(void) { return choice_open(BATTLE_BAR) && choice(BATTLE_BAR); }

// Each window asks for the height first, and then for its columns.
int hook_bar_height(Regs *g) {
  int on = is_extended();
  g_lbl_802AA4D4 = on ? 360 : 322;
  g_lbl_802AA4E4 = on ? 147.2f : 131.2f, g_lbl_802AA4EC = on ? 135.2f : 119.2f, g_lbl_802AA4F4 = on ? 55.2f : 47.2f;
  g_lbl_802AA488 = on ? 330.6f : 313.6f;
  if (on) g->r[3] = TALL;
  return 0;
}

int hook_bar_margin(Regs *g) {
  if (is_extended()) g->r[3] = MARGIN;
  return 0;
}

int hook_bar_width(Regs *g) {
  if (is_extended()) g->r[3] = WIDTH - 2 * MARGIN;
  return 0;
}

// Before a window is drawn: r4 to r7 are its place and size. What is in it was already placed; the window itself goes on to the edges.
int hook_bar_window(Regs *g) {
  int x = g->r[4], end = x + g->r[6];
  if (!is_extended() || g->r[5] != TOP + LOWER) return 0;
  if (x == MARGIN) x = 0;
  if (end == WIDTH - MARGIN) end = WIDTH;
  g->r[4] = x, g->r[5] = TOP, g->r[6] = end - x;
  g->r[7] = g->r[7] == HEIGHT ? BOTTOM - TOP : g->r[7] + LOWER;
  return 0;
}

// Before an arrow of a list is drawn, at the height in r7: they are on the frame.
int hook_bar_arrow(Regs *g) {
  if (!is_extended()) return 0;
  if (g->r[7] == TOP + LOWER) g->r[7] = TOP;
  if (g->r[7] == TOP + LOWER + BELOW) g->r[7] = BOTTOM - (HEIGHT - BELOW);
  return 0;
}
