#include "load/screen.h"

#include <coreinit/cache.h>
#include <coreinit/screen.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <malloc.h>
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <vpad/input.h>
#include <whb/proc.h>

#include "load/window.h"
#include "log.h"
#include "script.h"

static uint8_t *memory;
static uint32_t *picture;  // For the TV at 720p, and then the GamePad.
static char shown[640];
static int closed, controllers, returned;

static int open(void) {
  if (memory) return 1;
  OSScreenInit();
  uint32_t tv = OSScreenGetBufferSizeEx(SCREEN_TV), drc = OSScreenGetBufferSizeEx(SCREEN_DRC);
  picture = malloc((WINDOW_TV + WINDOW_DRC) * 4);
  memory = picture ? memalign(0x100, tv + drc) : 0;
  if (!memory) return free(picture), picture = 0, 0;
  memset(memory, 0, tv + drc), DCFlushRange(memory, tv + drc);
  OSScreenSetBufferEx(SCREEN_TV, memory), OSScreenSetBufferEx(SCREEN_DRC, memory + tv);
  log_line("screen of %lu and %lu bytes", (unsigned long)tv, (unsigned long)drc);
  return 1;
}

// A side's memory is as large as the console is set to. Each has two pictures, of which one shows: both are drawn, so it does not matter which.
static void put(OSScreenID side, uint8_t *to, const uint32_t *from, uint32_t dots, uint32_t across) {
  uint32_t half = OSScreenGetBufferSizeEx(side) / 2;
  if (half == dots * 4) memcpy(to, from, half);
  else if (half == WINDOW_LARGE * 4 && dots == WINDOW_TV) window_enlarge((uint32_t *)to, from);
  else {  // One we know nothing of: the system knows where a dot goes.
    for (int i = 0; i < 2; i++, OSScreenFlipBuffersEx(side)) {
      for (uint32_t j = 0; j < dots; j++) OSScreenPutPixelEx(side, j % across, j / across, from[j]);
      DCFlushRange(to, half * 2);
    }
    return;
  }
  memcpy(to + half, to, half), DCFlushRange(to, half * 2);
}

static void draw(void) {
  if (closed || !open()) return;
  uint32_t tv = OSScreenGetBufferSizeEx(SCREEN_TV);
  window_draw(picture, picture + WINDOW_TV, shown);
  if (returned) OSScreenSetBufferEx(SCREEN_TV, memory), OSScreenSetBufferEx(SCREEN_DRC, memory + tv), returned = 0;
  put(SCREEN_TV, memory, picture, WINDOW_TV, 1280), put(SCREEN_DRC, memory + tv, picture + WINDOW_TV, WINDOW_DRC, 896);
  OSScreenEnableEx(SCREEN_TV, 1), OSScreenEnableEx(SCREEN_DRC, 1);
  OSScreenFlipBuffersEx(SCREEN_TV), OSScreenFlipBuffersEx(SCREEN_DRC);
}

void screen_show(const char *text) {
  strncpy(shown, text, sizeof shown - 1);
  log_line("screen: %s", text);
  draw();
}

int screen_alive(void) {
  if (closed) return 0;
  OSTime since = OSGetTime();
  if (!WHBProcIsRunning()) closed = 1;
  // It only comes back once the HOME menu is gone, which had the screens for itself.
  if (!closed && memory && OSTicksToMilliseconds(OSGetTime() - since) > 100) returned = 1, draw();
  return !closed;
}

static int pressed(void) {
  VPADStatus pad;
  VPADReadError error;
  int answer = script_answer();
  if (answer == ANSWER_CLOSED) WHBProcStopRunning();
  if (answer >= 0) return answer;
  if (script_silent()) return 0;
  uint32_t a = 0, b = 0;
  if (VPADRead(VPAD_CHAN_0, &pad, 1, &error) > 0 && error == VPAD_READ_SUCCESS) a = pad.trigger & VPAD_BUTTON_A, b = pad.trigger & VPAD_BUTTON_B;
  if (!controllers) WPADEnableURCC(1), KPADInit(), WPADEnableURCC(1), controllers = 1;
  for (int i = 0; i < 4; i++) {
    KPADStatus status;
    KPADError problem;
    if (KPADReadEx((KPADChan)i, &status, 1, &problem) < 1 || problem != KPAD_ERROR_OK) continue;
    if (status.extensionType == WPAD_EXT_PRO_CONTROLLER) a |= status.pro.trigger & WPAD_PRO_BUTTON_A, b |= status.pro.trigger & WPAD_PRO_BUTTON_B;
    else if (status.extensionType == WPAD_EXT_CLASSIC || status.extensionType == WPAD_EXT_MPLUS_CLASSIC) a |= status.classic.trigger & WPAD_CLASSIC_BUTTON_A, b |= status.classic.trigger & WPAD_CLASSIC_BUTTON_B;
    a |= status.trigger & WPAD_BUTTON_A, b |= status.trigger & WPAD_BUTTON_B;
  }
  return a ? ANSWER_A : b ? ANSWER_B : 0;
}

int screen_ask(const char *text, int answers) {
  if (!closed) screen_show(text);
  while (screen_alive()) {
    int answer = pressed();
    if (answer & answers) return answer;
    OSSleepTicks(OSMillisecondsToTicks(16));
  }
  return ANSWER_CLOSED;
}

void screen_close(void) {
  if (!memory) return;
  if (closed) {  // They are the system's by now. Turned off here, the console never gets back to its menu.
    log_line("screen: left to the system");
    return;
  }
  log_line("screen: turned off");
  OSScreenEnableEx(SCREEN_TV, 0), OSScreenEnableEx(SCREEN_DRC, 0);
  OSScreenShutdown();
  free(memory), free(picture), memory = 0, picture = 0;
}
