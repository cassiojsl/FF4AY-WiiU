#include "buttons.h"

// In the order of the values in choices.c.
static const uint32_t bits[BUTTONS] = {WPAD_CLASSIC_BUTTON_A, WPAD_CLASSIC_BUTTON_B, WPAD_CLASSIC_BUTTON_X, WPAD_CLASSIC_BUTTON_Y, WPAD_CLASSIC_BUTTON_L,
                                       WPAD_CLASSIC_BUTTON_R, WPAD_CLASSIC_BUTTON_ZL, WPAD_CLASSIC_BUTTON_ZR, WPAD_CLASSIC_BUTTON_PLUS, WPAD_CLASSIC_BUTTON_MINUS};
enum { ALL = WPAD_CLASSIC_BUTTON_A | WPAD_CLASSIC_BUTTON_B | WPAD_CLASSIC_BUTTON_X | WPAD_CLASSIC_BUTTON_Y | WPAD_CLASSIC_BUTTON_L | WPAD_CLASSIC_BUTTON_R |
             WPAD_CLASSIC_BUTTON_ZL | WPAD_CLASSIC_BUTTON_ZR | WPAD_CLASSIC_BUTTON_PLUS | WPAD_CLASSIC_BUTTON_MINUS };
static int plain, pressed = -1;
static uint32_t down;  // Of the ten, as they are on the controller.
static uint32_t held;  // By what was in force before: hidden until it is let go, or it would count as a press of something else.

static uint32_t changed(uint32_t buttons) {
  uint32_t to = buttons;
  for (int i = 0; i < BUTTONS; i++) to &= ~bits[i];
  for (int i = 0; i < BUTTONS; i++) if (buttons & bits[choice(FIRST_BUTTON + i)]) to |= bits[i];
  return to;
}

// The file can be written by hand, with the same button for two commands. The one that was asked for keeps it, and the other gets one that is left.
static void share_out(void) {
  uint32_t taken = 0, settled = 0;
  for (int asked = 1; asked >= 0; asked--) {
    for (int i = 0; i < BUTTONS; i++) {
      int button = choice(FIRST_BUTTON + i);
      if (settled >> i & 1 || (button != i) != asked || taken >> button & 1) continue;
      taken |= 1u << button, settled |= 1u << i;
    }
  }
  for (int i = 0, button = 0; i < BUTTONS; i++) {
    if (settled >> i & 1) continue;
    while (taken >> button & 1) button++;
    taken |= 1u << button, choice_set(FIRST_BUTTON + i, button);
  }
}

void buttons_apply(WiiPad *pads, int count) {
  uint32_t now = 0;
  share_out();
  for (int i = 0; i < count; i++) if (pads[i].kind == KIND_CLASSIC) now |= pads[i].classic.hold & ALL;
  for (int i = 0; i < count; i++) {
    if (pads[i].kind != KIND_CLASSIC) continue;
    for (int b = 0; b < BUTTONS; b++) if (pads[i].classic.trigger & bits[b]) pressed = b;
    pads[i].classic.hold &= ~held, pads[i].classic.trigger &= ~held, pads[i].classic.release &= ~held;
    if (plain) continue;
    pads[i].classic.hold = changed(pads[i].classic.hold);
    pads[i].classic.trigger = changed(pads[i].classic.trigger);
    pads[i].classic.release = changed(pads[i].classic.release);
  }
  if (count) held &= now, down = now;
}

void buttons_set(int command, int button) {
  int before = choice(FIRST_BUTTON + command);
  for (int i = 0; i < BUTTONS; i++) if (choice(FIRST_BUTTON + i) == button) choice_set(FIRST_BUTTON + i, before);
  choice_set(FIRST_BUTTON + command, button);
}

void buttons_reset(void) {
  for (int i = 0; i < BUTTONS; i++) choice_set(FIRST_BUTTON + i, i);
}

void buttons_as_they_are(int on) {
  if (plain != on) held = down;
  plain = on;
}

int buttons_pressed(void) {
  int was = pressed;
  pressed = -1;
  return was;
}
