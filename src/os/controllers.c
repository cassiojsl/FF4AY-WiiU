#include "controllers.h"

#include <string.h>

enum { HOME = WPAD_BUTTON_HOME, CLASSIC_HOME = WPAD_CLASSIC_BUTTON_HOME, CLASSIC_BUTTONS = 0xFFFF & ~CLASSIC_HOME, SILENCE = 30 };

static uint32_t classic(uint32_t gamepad) {
  static const struct { uint32_t from, to; } pairs[] = {
    {VPAD_BUTTON_UP, WPAD_CLASSIC_BUTTON_UP}, {VPAD_BUTTON_DOWN, WPAD_CLASSIC_BUTTON_DOWN},
    {VPAD_BUTTON_LEFT, WPAD_CLASSIC_BUTTON_LEFT}, {VPAD_BUTTON_RIGHT, WPAD_CLASSIC_BUTTON_RIGHT},
    {VPAD_BUTTON_A, WPAD_CLASSIC_BUTTON_A}, {VPAD_BUTTON_B, WPAD_CLASSIC_BUTTON_B},
    {VPAD_BUTTON_X, WPAD_CLASSIC_BUTTON_X}, {VPAD_BUTTON_Y, WPAD_CLASSIC_BUTTON_Y},
    {VPAD_BUTTON_L, WPAD_CLASSIC_BUTTON_L}, {VPAD_BUTTON_R, WPAD_CLASSIC_BUTTON_R},
    {VPAD_BUTTON_ZL, WPAD_CLASSIC_BUTTON_ZL}, {VPAD_BUTTON_ZR, WPAD_CLASSIC_BUTTON_ZR},
    {VPAD_BUTTON_PLUS, WPAD_CLASSIC_BUTTON_PLUS}, {VPAD_BUTTON_MINUS, WPAD_CLASSIC_BUTTON_MINUS},
  };
  uint32_t to = 0;
  for (unsigned i = 0; i < sizeof pairs / sizeof *pairs; i++) {
    if (gamepad & pairs[i].from) to |= pairs[i].to;
  }
  return to;
}

static int kind_of(uint8_t extension) {
  switch (extension) {
    case WPAD_EXT_NUNCHUK: case WPAD_EXT_MPLUS_NUNCHUK: return KIND_NUNCHUK;
    case WPAD_EXT_CLASSIC: case WPAD_EXT_MPLUS_CLASSIC: case WPAD_EXT_PRO_CONTROLLER: return KIND_CLASSIC;
    default: return KIND_REMOTE;  // Whatever is plugged into it, its own buttons work.
  }
}

static int finish(Device *d, WiiPad *out, int written, int room) {
  if (written) {
    d->last = out[0], d->kind = out[0].kind, d->silent = 0;
    return written;
  }
  if (d->kind == KIND_NONE || room < 1) return 0;
  if (d->silent < SILENCE) d->silent++;
  else memset(&d->last, 0, sizeof d->last), d->last.kind = (uint8_t)d->kind;
  out[0] = d->last;
  out[0].trigger = out[0].release = 0;
  if (d->kind == KIND_CLASSIC) out[0].classic.trigger = out[0].classic.release = 0;
  return 1;
}

int device_gamepad(Device *d, const VPADStatus *samples, int count, WiiPad *out, int room) {
  int n = 0;
  for (; n < count && n < room; n++) {
    const VPADStatus *from = &samples[n];
    WiiPad *to = &out[n];
    memset(to, 0, sizeof *to);
    to->kind = KIND_CLASSIC;
    to->classic.hold = classic(from->hold), to->classic.trigger = classic(from->trigger), to->classic.release = classic(from->release);
    to->classic.left[0] = from->leftStick.x, to->classic.left[1] = from->leftStick.y;
    to->classic.right[0] = from->rightStick.x, to->classic.right[1] = from->rightStick.y;
  }
  return finish(d, out, n, room);
}

int device_wireless(Device *d, const KPADStatus *samples, int count, WiiPad *out, int room) {
  int n = 0;
  for (int i = 0; i < count && n < room; i++) {
    if (samples[i].error) continue;
    WiiPad *to = &out[n++];
    memcpy(to, &samples[i], sizeof *to);
    to->kind = kind_of(samples[i].extensionType);
    to->hold &= ~HOME, to->trigger &= ~HOME, to->release &= ~HOME;
    if (to->kind != KIND_CLASSIC) continue;
    to->classic.hold &= CLASSIC_BUTTONS, to->classic.trigger &= CLASSIC_BUTTONS, to->classic.release &= CLASSIC_BUTTONS;
    if (samples[i].extensionType == WPAD_EXT_PRO_CONTROLLER) to->classic.triggers[0] = to->classic.triggers[1] = 0;  // There it tells of the battery.
  }
  return finish(d, out, n, room);
}

void device_gone(Device *d) {
  memset(d, 0, sizeof *d);
  d->kind = KIND_NONE;
}

int device_active(const WiiPad *pads, int count) {
  for (int i = 0; i < count; i++) {
    if (pads[i].trigger) return 1;
    if (pads[i].kind != KIND_CLASSIC) continue;
    if (pads[i].classic.trigger) return 1;
    const float *axes = pads[i].classic.left;
    if (axes[0] > 0.5f || axes[0] < -0.5f || axes[1] > 0.5f || axes[1] < -0.5f) return 1;
  }
  return 0;
}

int choose_device(int current, int pressed0, int pressed1, int there0, int there1) {
  if (!there0 && !there1) return -1;
  if (!there0 || !there1) return there1;
  if (current < 0) return 0;
  return pressed0 == pressed1 ? current : pressed1 != 0;
}

uint32_t clicks_gamepad(const VPADStatus *samples, int count) {
  uint32_t clicks = 0;
  for (int i = 0; i < count; i++) {
    if (samples[i].trigger & VPAD_BUTTON_STICK_L) clicks |= CLICK_LEFT;
    if (samples[i].trigger & VPAD_BUTTON_STICK_R) clicks |= CLICK_RIGHT;
  }
  return clicks;
}

uint32_t clicks_wireless(const KPADStatus *samples, int count) {
  uint32_t clicks = 0;
  for (int i = 0; i < count; i++) {
    if (samples[i].extensionType != WPAD_EXT_PRO_CONTROLLER) continue;
    if (samples[i].pro.trigger & WPAD_PRO_BUTTON_STICK_L) clicks |= CLICK_LEFT;
    if (samples[i].pro.trigger & WPAD_PRO_BUTTON_STICK_R) clicks |= CLICK_RIGHT;
  }
  return clicks;
}
