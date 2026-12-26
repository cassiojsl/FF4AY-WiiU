// The first screen, about the wrist strap of the Wii Remote, is not shown: the Wii U has its own.
#include <stdint.h>

extern uint32_t g_lbl_802A96A8;  // Set once that screen has been up for a second.

int g_fn_8001BE28(void) {  // Called each frame until it says it is done.
  g_lbl_802A96A8 = 1;
  return 1;
}
