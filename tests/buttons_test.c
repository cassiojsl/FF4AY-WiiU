// Runs in Cemu by itself: which button does what.
#include <string.h>
#include <whb/proc.h>

#include "log.h"
#include "mods/buttons.h"

static int bad;
#define CHECK(condition) do { if (!(condition)) { log_line("bad line %d: %s", __LINE__, #condition); bad = 1; } } while (0)
enum { A, B, X, Y, L, R, ZL, ZR, PLUS, MINUS, UP = 0x1 };

static WiiPad pad;
static uint32_t through(int kind, uint32_t buttons) {
  memset(&pad, 0, sizeof pad);
  pad.kind = (uint8_t)kind, pad.hold = buttons, pad.classic.hold = pad.classic.trigger = pad.classic.release = buttons;
  buttons_apply(&pad, 1);
  CHECK(pad.classic.hold == pad.classic.trigger && pad.classic.hold == pad.classic.release && pad.hold == buttons);
  return pad.classic.hold;
}

int main(void) {
  WHBProcInit();
  log_open();
  choices_reset();
  CHECK(through(KIND_CLASSIC, 0xFFFF) == 0xFFFF && through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_A) == WPAD_CLASSIC_BUTTON_A);
  buttons_set(A, B);
  CHECK(choice(FIRST_BUTTON + A) == B && choice(FIRST_BUTTON + B) == A);
  CHECK(through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_A | UP) == (WPAD_CLASSIC_BUTTON_B | UP));
  CHECK(through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_B) == WPAD_CLASSIC_BUTTON_A);
  CHECK(through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_X) == WPAD_CLASSIC_BUTTON_X);
  CHECK(through(KIND_REMOTE, WPAD_CLASSIC_BUTTON_A) == WPAD_CLASSIC_BUTTON_A && through(KIND_NUNCHUK, WPAD_CLASSIC_BUTTON_A) == WPAD_CLASSIC_BUTTON_A);
  buttons_set(A, ZR);  // Three in a round: still one for each.
  CHECK(choice(FIRST_BUTTON + A) == ZR && choice(FIRST_BUTTON + B) == A && choice(FIRST_BUTTON + ZR) == B);
  CHECK(through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_ZR) == WPAD_CLASSIC_BUTTON_A && through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_B) == WPAD_CLASSIC_BUTTON_ZR);
  buttons_set(A, ZR);
  CHECK(choice(FIRST_BUTTON + A) == ZR && choice(FIRST_BUTTON + B) == A);
  buttons_as_they_are(1);
  CHECK(through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_A) == WPAD_CLASSIC_BUTTON_A);
  CHECK(buttons_pressed() == A && buttons_pressed() == -1);
  through(KIND_CLASSIC, UP);
  CHECK(buttons_pressed() == -1);
  buttons_as_they_are(0);
  through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_MINUS);
  CHECK(buttons_pressed() == MINUS);
  buttons_reset();
  for (int i = 0; i < BUTTONS; i++) CHECK(choice(FIRST_BUTTON + i) == i);
  // By hand, with one line for two commands: what was asked for stays, and the other gets what is left.
  choices_line("button_b=A\n"), choices_line("button_zl=ZR\n"), choices_line("button_zr=ZL\n");
  CHECK(through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_A) == WPAD_CLASSIC_BUTTON_B && choice(FIRST_BUTTON + A) == B && choice(FIRST_BUTTON + B) == A);
  CHECK(choice(FIRST_BUTTON + ZL) == ZR && choice(FIRST_BUTTON + ZR) == ZL);
  // B, that does what A did, opens the page and is still held: not a press of something else, there or as it closes.
  CHECK(through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_B) == WPAD_CLASSIC_BUTTON_A);
  for (int on = 1; on >= 0; on--) {
    buttons_as_they_are(on);
    CHECK(through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_B | UP) == UP && through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_B | WPAD_CLASSIC_BUTTON_X) == WPAD_CLASSIC_BUTTON_X);
    CHECK(through(KIND_CLASSIC, 0) == 0);
    CHECK(through(KIND_CLASSIC, WPAD_CLASSIC_BUTTON_B) == (on ? WPAD_CLASSIC_BUTTON_B : WPAD_CLASSIC_BUTTON_A));
  }
  log_line(bad ? "buttons: failed" : "buttons: ok");
  log_close();
  WHBProcShutdown();
  return 0;
}
