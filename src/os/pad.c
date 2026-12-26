// The Wii's controllers, from those of the Wii U. The first player has the GamePad and the first wireless one, whichever pressed
// something last; the others have a wireless one each.
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include <string.h>
#include <vpad/input.h>

#include "controllers.h"
#include "log.h"
#include "mods/buttons.h"
#include "script.h"
#include "text.h"

enum { PLAYERS = 4, SAMPLES = 16, NO_CONTROLLER = -1, WIRELESS = 0, GAMEPAD = 1 };

static Device wireless[PLAYERS] = {{KIND_NONE, {0}, 0}, {KIND_NONE, {0}, 0}, {KIND_NONE, {0}, 0}, {KIND_NONE, {0}, 0}}, gamepad = {KIND_NONE, {0}, 0};
static WiiPad found[2][SAMPLES];  // What each of a player's two had, from WPADProbe to the KPADRead after it.
static int counts[2], chosen = -1;
static uint32_t clicks;

uint32_t pad_clicks(void) {
  uint32_t were = clicks;
  clicks = 0;
  return were;
}

static int read_wireless(int player) {
  static KPADStatus samples[SAMPLES];
  int count = 0;
  if (script_active()) {
    static uint32_t before;
    if (player || !script_has_remote()) return device_gone(&wireless[player]), 0;
    memset(samples, 0, sizeof *samples);
    samples[0].hold = script_remote();
    samples[0].trigger = samples[0].hold & ~before, samples[0].release = before & ~samples[0].hold;
    before = samples[0].hold;
    count = 1;
  } else {
    WPADExtensionType type;
    KPADError error = KPAD_ERROR_OK;
    WPADError probe = WPADProbe((WPADChan)player, &type);
    if (probe == WPAD_ERROR_NO_CONTROLLER) return device_gone(&wireless[player]), 0;
    if (probe == WPAD_ERROR_NONE) count = (int)KPADReadEx((KPADChan)player, samples, SAMPLES, &error);  // Else it is only busy.
    if (error != KPAD_ERROR_OK) count = 0;
  }
  if (!player) clicks |= clicks_wireless(samples, count);
  return device_wireless(&wireless[player], samples, count, found[WIRELESS], SAMPLES);
}

static int read_gamepad(void) {
  static VPADStatus samples[SAMPLES];
  int count = 0;
  if (script_active()) {
    static uint32_t before;
    if (!script_has_gamepad()) return 0;
    memset(samples, 0, sizeof *samples);
    samples[0].hold = script_gamepad();
    samples[0].trigger = samples[0].hold & ~before, samples[0].release = before & ~samples[0].hold;
    before = samples[0].hold;
    count = 1;
  } else {
    VPADReadError error = VPAD_READ_SUCCESS;
    count = VPADRead(VPAD_CHAN_0, samples, SAMPLES, &error);
    if (error == VPAD_READ_INVALID_CONTROLLER) return device_gone(&gamepad), 0;
    if (error != VPAD_READ_SUCCESS) count = 0;
  }
  clicks |= clicks_gamepad(samples, count);
  return device_gamepad(&gamepad, samples, count, found[GAMEPAD], SAMPLES);
}

static void tell(int player, int kind) {
  static int told[PLAYERS] = {KIND_NONE, KIND_NONE, KIND_NONE, KIND_NONE};
  static const char *const names[] = {"none", "remote", "remote and nunchuk", "classic"};
  if (kind == told[player]) return;
  told[player] = kind;
  log_line("controller %d: %s", player + 1, names[kind - KIND_NONE]);
}

// The game asks this of a player and then reads it, once a frame.
int g_WPADProbe(int player, uint32_t *type) {
  static int current = -1;
  counts[WIRELESS] = read_wireless(player), counts[GAMEPAD] = 0, chosen = WIRELESS;
  if (!player) {
    counts[GAMEPAD] = read_gamepad();
    chosen = current = choose_device(current, device_active(found[WIRELESS], counts[WIRELESS]), device_active(found[GAMEPAD], counts[GAMEPAD]),
                                     wireless[0].kind != KIND_NONE, gamepad.kind != KIND_NONE);
  }
  int kind = chosen == GAMEPAD ? gamepad.kind : wireless[player].kind;
  tell(player, kind);
  *type = kind == KIND_NONE ? WPAD_EXT_DEV_NOT_FOUND : (uint32_t)kind;
  return kind == KIND_NONE ? NO_CONTROLLER : 0;
}

int g_KPADRead(int player, WiiPad *out, uint32_t room) {
  int count = chosen < 0 ? 0 : counts[chosen];
  if (count > (int)room) count = (int)room;
  if (count) memcpy(out, found[chosen], count * sizeof *out);
  buttons_apply(out, count);
  if (!player) text_new_frame();
  return count;
}

void g_KPADInit(void) {
  WPADEnableURCC(1);  // The Pro Controller, which is off unless asked for.
  KPADInit();
  WPADEnableURCC(1);  // Which of the two orders counts is not written anywhere.
}

void g_KPADEnableDPD(int player) { KPADEnableDPD((KPADChan)player); }
void g_KPADDisableDPD(int player) { KPADDisableDPD((KPADChan)player); }
void g_WPADRegisterAllocator(void) {}  // The Wii U's has memory of its own.

// The GameCube's. The game never looks at their buttons, only at whether there is one.
int g_PADInit(void) { return 1; }
uint32_t g_PADRead(uint8_t *status) {  // Four, 12 bytes each.
  memset(status, 0, 48);
  for (int i = 0; i < 4; i++) status[i * 12 + 10] = (uint8_t)NO_CONTROLLER;
  return 0;
}
