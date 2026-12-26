// Runs in Cemu by itself: the Wii U's controllers, from samples made here, as the game will see them.
#include <string.h>
#include <whb/proc.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>

#include "log.h"
#include "os/controllers.h"

static int bad;
#define CHECK(condition) do { if (!(condition)) { log_line("bad line %d: %s", __LINE__, #condition); bad = 1; } } while (0)
#define DONE(name) do { log_line("%s %s", bad ? "bad" : "ok", name); bad = 0; } while (0)

static VPADStatus pad[4];
static KPADStatus remote[4];
static WiiPad out[16];
static Device d;

static void fresh(void) {
  memset(pad, 0, sizeof pad), memset(remote, 0, sizeof remote), memset(out, 0, sizeof out), memset(&d, 0, sizeof d);
  d.kind = KIND_NONE;
}

static void buttons(void) {
  static const uint32_t pairs[][2] = {{0x0200, 0x1}, {0x0800, 0x2}, {0x0040, 0x4}, {0x2000, 0x8}, {0x8000, 0x10}, {0x1000, 0x20},
    {0x4000, 0x40}, {0x0080, 0x80}, {0x0010, 0x200}, {0x0008, 0x400}, {0x0004, 0x1000}, {0x0020, 0x2000}, {0x0100, 0x4000},
    {0x0400, 0x8000}, {0x00010000, 0}, {0x0001, 0}, {0x00020000, 0}, {0x00040000, 0}, {0x8600, 0x8011}};
  for (unsigned i = 0; i < sizeof pairs / sizeof *pairs; i++) {
    fresh();
    pad[0].hold = pad[0].trigger = pairs[i][0], pad[0].release = pairs[i][0];
    CHECK(device_gamepad(&d, pad, 1, out, 16) == 1);
    CHECK(out[0].classic.hold == pairs[i][1] && out[0].classic.trigger == pairs[i][1] && out[0].classic.release == pairs[i][1]);
    CHECK(out[0].kind == KIND_CLASSIC && d.kind == KIND_CLASSIC && !out[0].error && !out[0].hold);
  }
  DONE("buttons");
}

static void sticks(void) {
  fresh();
  pad[0].leftStick.x = 0.5f, pad[0].leftStick.y = -0.25f, pad[0].rightStick.x = -1, pad[0].rightStick.y = 0.75f;
  device_gamepad(&d, pad, 1, out, 16);
  CHECK(out[0].classic.left[0] == 0.5f && out[0].classic.left[1] == -0.25f);
  CHECK(out[0].classic.right[0] == -1 && out[0].classic.right[1] == 0.75f);
  CHECK((char *)out[0].classic.left - (char *)out == 0x6C && (char *)out[0].classic.right - (char *)out == 0x74);
  DONE("sticks");
}

static void kinds(void) {
  static const int pairs[][2] = {{0, 0}, {1, 1}, {2, 2}, {5, 0}, {6, 1}, {7, 2}, {0x1f, 2}, {3, 0}, {0x12, 0}, {0xff, 0}};
  for (unsigned i = 0; i < sizeof pairs / sizeof *pairs; i++) {
    fresh();
    remote[0].extensionType = pairs[i][0], remote[0].hold = 0x100, remote[0].nunchuk.stick.x = 0.5f;
    CHECK(device_wireless(&d, remote, 1, out, 16) == 1);
    CHECK(out[0].kind == pairs[i][1] && d.kind == pairs[i][1] && out[0].hold == 0x100);
  }
  DONE("kinds");
}

static void pro(void) {
  fresh();
  remote[0].extensionType = 0x1f, remote[0].pro.hold = 0x00030010, remote[0].pro.leftStick.x = 0.5f, remote[0].pro.rightStick.y = 0.25f;
  remote[0].pro.charging = 1, remote[0].pro.wired = 1;
  device_wireless(&d, remote, 1, out, 16);
  CHECK(out[0].classic.hold == 0x10 && out[0].classic.left[0] == 0.5f && out[0].classic.right[1] == 0.25f);
  CHECK(out[0].classic.triggers[0] == 0 && out[0].classic.triggers[1] == 0);
  DONE("pro");
}

static void home(void) {
  fresh();
  pad[0].hold = pad[0].trigger = pad[0].release = VPAD_BUTTON_HOME;
  device_gamepad(&d, pad, 1, out, 16);
  CHECK(!out[0].classic.hold && !out[0].classic.trigger && !out[0].classic.release && !out[0].trigger);
  for (int kind = 0; kind < 3; kind++) {
    fresh();
    remote[0].extensionType = kind == 2 ? 0x1f : kind;
    remote[0].hold = remote[0].trigger = remote[0].release = 0x8100;
    if (kind == 2) remote[0].pro.hold = remote[0].pro.trigger = remote[0].pro.release = 0x810;
    device_wireless(&d, remote, 1, out, 16);
    CHECK(out[0].hold == 0x100 && out[0].trigger == 0x100 && out[0].release == 0x100);
    if (kind == 2) CHECK(out[0].classic.hold == 0x10 && out[0].classic.trigger == 0x10 && out[0].classic.release == 0x10);
  }
  DONE("home");
}

static void held(void) {
  fresh();
  pad[0].hold = pad[0].trigger = VPAD_BUTTON_A;
  device_gamepad(&d, pad, 1, out, 16);
  CHECK(device_gamepad(&d, pad, 0, out, 16) == 1 && out[0].classic.hold == 0x10 && !out[0].classic.trigger);
  fresh();
  remote[0].hold = remote[0].trigger = 0x100;
  device_wireless(&d, remote, 1, out, 16);
  CHECK(device_wireless(&d, remote, 0, out, 16) == 1 && out[0].hold == 0x100 && !out[0].trigger);
  remote[0].hold = 0, remote[0].error = -1;  // A sample that failed says nothing of the buttons.
  CHECK(device_wireless(&d, remote, 1, out, 16) == 1 && out[0].hold == 0x100 && !out[0].error);
  for (int i = 0; i < 28; i++) CHECK(device_wireless(&d, remote, 0, out, 16) == 1 && out[0].hold == 0x100);
  for (int i = 0; i < 3; i++) device_wireless(&d, remote, 0, out, 16);
  CHECK(device_wireless(&d, remote, 0, out, 16) == 1 && !out[0].hold && d.kind == KIND_REMOTE);  // Silent for half a second: let go.
  remote[0].error = 0, remote[0].hold = 0x100;
  device_wireless(&d, remote, 1, out, 16);
  CHECK(device_wireless(&d, remote, 0, out, 16) == 1 && out[0].hold == 0x100);
  DONE("held");
}

static void order(void) {
  fresh();
  for (int i = 0; i < 3; i++) remote[i].hold = 1 << i, pad[i].hold = 0x100 << i;
  CHECK(device_wireless(&d, remote, 3, out, 16) == 3 && out[0].hold == 1 && out[1].hold == 2 && out[2].hold == 4);
  memset(out, 0, sizeof out);
  CHECK(device_wireless(&d, remote, 3, out, 2) == 2 && out[0].hold == 1 && out[1].hold == 2 && !out[2].hold && d.last.hold == 1);
  CHECK(device_gamepad(&d, pad, 3, out, 2) == 2 && out[0].classic.hold == 0x4000 && out[1].classic.hold == 1);
  CHECK(device_gamepad(&d, pad, 3, out, 0) == 0);
  DONE("order");
}

static void gone(void) {
  fresh();
  CHECK(device_gamepad(&d, pad, 0, out, 16) == 0 && device_wireless(&d, remote, 0, out, 16) == 0);
  pad[0].hold = VPAD_BUTTON_A;
  device_gamepad(&d, pad, 1, out, 16);
  device_gone(&d);
  CHECK(d.kind == KIND_NONE && device_gamepad(&d, pad, 0, out, 16) == 0);
  DONE("gone");
}

static void active(void) {
  fresh();
  remote[0].trigger = 0x100;
  CHECK(device_active(out, device_wireless(&d, remote, 1, out, 16)));
  fresh();
  pad[0].leftStick.x = 0.1f;
  CHECK(!device_active(out, device_gamepad(&d, pad, 1, out, 16)));
  pad[0].leftStick.x = -0.7f;
  CHECK(device_active(out, device_gamepad(&d, pad, 1, out, 16)));
  DONE("active");
}

static void choose(void) {
  CHECK(choose_device(-1, 0, 0, 1, 0) == 0 && choose_device(-1, 0, 0, 0, 1) == 1 && choose_device(-1, 0, 0, 0, 0) == -1);
  CHECK(choose_device(0, 0, 0, 1, 1) == 0 && choose_device(1, 0, 0, 1, 1) == 1);
  CHECK(choose_device(0, 0, 1, 1, 1) == 1 && choose_device(1, 1, 0, 1, 1) == 0 && choose_device(0, 1, 1, 1, 1) == 0);
  CHECK(choose_device(0, 0, 0, 0, 1) == 1 && choose_device(1, 0, 0, 1, 0) == 0 && choose_device(1, 0, 0, 0, 0) == -1);
  DONE("choose");
}

// The sticks pressed in, which the game has no button for. A Classic Controller's and a Wii Remote's bits there are others.
static void clicks(void) {
  fresh();
  pad[0].trigger = 0x00020000, pad[1].trigger = 0x00040000;
  CHECK(clicks_gamepad(pad, 1) == CLICK_RIGHT);
  CHECK(clicks_gamepad(pad, 2) == (CLICK_RIGHT | CLICK_LEFT));
  pad[0].hold = 0x00020000, pad[0].trigger = 0;
  CHECK(clicks_gamepad(pad, 1) == 0);  // Only as they go down.
  remote[0].extensionType = WPAD_EXT_PRO_CONTROLLER, remote[0].pro.trigger = 0x00010000;
  remote[1].extensionType = WPAD_EXT_PRO_CONTROLLER, remote[1].pro.trigger = 0x00020000;
  CHECK(clicks_wireless(remote, 1) == CLICK_RIGHT);
  CHECK(clicks_wireless(remote, 2) == (CLICK_RIGHT | CLICK_LEFT));
  remote[0].extensionType = WPAD_EXT_CLASSIC;
  CHECK(clicks_wireless(remote, 1) == 0);
  DONE("clicks");
}

int main(void) {
  WHBProcInit();
  log_open();
  buttons(), sticks(), kinds(), pro(), home(), held(), order(), gone(), active(), choose(), clicks();
  log_line("controllers: end");
  while (WHBProcIsRunning()) OSSleepTicks(OSMillisecondsToTicks(16));
  log_close();
  WHBProcShutdown();
  return 0;
}
