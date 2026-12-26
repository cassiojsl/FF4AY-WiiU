#include "ax.h"

#include <coreinit/interrupts.h>
#include <coreinit/time.h>

#include "game.h"
#include "log.h"
#include "mods/choices.h"
#include "mixer.h"
#include "output.h"
#include "script.h"

enum { VOICES = 96 };
extern Voice *g_lbl_802A9C30;           // What the chip sees of each voice.
extern void *g_lbl_802A9BCC;            // Called at each block: the music follows from here.
extern uint16_t g_lbl_802A9B7E;         // The volume of everything
extern struct { uint16_t from[2]; int16_t step; } g_lbl_80218E20[2];  // What voices cut short leave on the left and on the right, fading.
void g___AXSyncPBs(uint32_t), g___AXPrintStudio(void), g___AXServiceCallbackStack(void);
void g_fn_800D01F8(void *surround, void *out, void **remotes);  // The chip's list of work, and how long it takes it.
extern uint8_t g_lbl_8028D060[0x100];   // The silence that voices end in.

static SoundWork work;

static void fade(int32_t to[MIXER_FRAME], int side) {
  int32_t level = (int32_t)((uint32_t)g_lbl_80218E20[side].from[0] << 16 | g_lbl_80218E20[side].from[1]);
  for (int i = 0; i < MIXER_FRAME; i++) to[i] = level, level += g_lbl_80218E20[side].step;
}

// One block of 3 ms, in the order of the Wii.
static void ax_frame(int16_t out[2 * MIXER_FRAME]) {
  static int32_t left[MIXER_FRAME], right[MIXER_FRAME];
  static uint16_t volume;
  OSTime start = OSGetTime();
  int enabled = OSDisableInterrupts();
  game_enter(g___AXSyncPBs, 0, 0);
  game_enter(g___AXPrintStudio, 0, 0);
  OSRestoreInterrupts(enabled);
  fade(left, 0), fade(right, 1);
  uint32_t voices = 0;
  for (Voice *v = g_lbl_802A9C30; v < g_lbl_802A9C30 + VOICES; v++) {
    if (v->running == 1) mixer_voice(v, left, right), voices++;
  }
  uint16_t next = (uint16_t)(g_lbl_802A9B7E * choice(VOLUME) / 100);
  mixer_finish(left, right, volume, next, out);
  volume = next;
  enabled = OSDisableInterrupts();
  game_enter(g___AXServiceCallbackStack, 0, 0);
  if (g_lbl_802A9BCC) game_enter(g_lbl_802A9BCC, 0, 0);
  OSRestoreInterrupts(enabled);
  uint64_t ticks = (uint64_t)(OSGetTime() - start);
  work.ticks += ticks, work.blocks++;
  if (ticks > work.worst) work.worst = ticks;
  if (voices > work.most_voices) work.most_voices = voices;
}

SoundWork sound_work(void) {
  int enabled = OSDisableInterrupts();
  SoundWork now = work;
  work = (SoundWork){0};
  OSRestoreInterrupts(enabled);
  return now;
}

void g___AXOutInit(uint32_t mode) {
  (void)mode;
  static int32_t nowhere[4 * MIXER_FRAME];
  static void *remotes[4] = {nowhere, nowhere, nowhere, nowhere};
  g_fn_800D01F8(nowhere, nowhere, remotes);  // For the time of the work without voices, which is taken from what there is for them.
  mixer_open();
  mixer_allow(g_lbl_8028D060, sizeof g_lbl_8028D060);
  log_line("sound: %s", output_open(ax_frame, script_silent()) ? "open" : "none");
}

void g___AXOutQuit(void) {
  output_close();
  g_lbl_802A9BCC = 0;
}

void g_AIInit(void *stack) { (void)stack; }
void *g_AIRegisterDMACallback(void *callback) { (void)callback; return 0; }
