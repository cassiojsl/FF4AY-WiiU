// The Wii U's controllers as the game knows those of the Wii. Reads no hardware: pad.c does.
#pragma once
#include <padscore/kpad.h>
#include <stdint.h>
#include <vpad/input.h>

enum { KIND_NONE = -1, KIND_REMOTE = 0, KIND_NUNCHUK = 1, KIND_CLASSIC = 2 };

// The Wii's KPADStatus. The Wii U's begins the same way, and is longer.
typedef struct {
  uint32_t hold, trigger, release;
  uint8_t motion[0x50];
  uint8_t kind;
  int8_t error, pointing;
  uint8_t format;
  union {
    struct { uint32_t hold, trigger, release; float left[2], right[2], triggers[2]; } classic;
    uint8_t extension[0x50];
  };
} WiiPad;
_Static_assert(sizeof(WiiPad) == 0xB0, "as the game steps through them");

typedef struct { int kind; WiiPad last; int silent; } Device;  // kind is KIND_NONE while there is none.

// Both take what the console gave since the last time, newest first, and return how many they wrote. When it gave nothing
// new, what was held still is: the game takes no samples for no buttons. After half a second of that, nothing is held.
int device_gamepad(Device *d, const VPADStatus *samples, int count, WiiPad *out, int room);
int device_wireless(Device *d, const KPADStatus *samples, int count, WiiPad *out, int room);
void device_gone(Device *d);

// The sticks that were pressed in, which the Wii's controllers could not do.
enum { CLICK_LEFT = 1, CLICK_RIGHT = 2 };
uint32_t clicks_gamepad(const VPADStatus *samples, int count);
uint32_t clicks_wireless(const KPADStatus *samples, int count);
uint32_t pad_clicks(void);  // pad.c: of the first player, since this was last asked.

int device_active(const WiiPad *pads, int count);        // Whether any button went down or a stick is well off its centre.

// Which of two devices commands a player: the one there is, or the last to press something. -1 for none.
int choose_device(int current, int pressed0, int pressed1, int there0, int there1);
