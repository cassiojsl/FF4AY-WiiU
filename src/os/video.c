// The Wii's video interface, as a clock: one field for each refresh of the Wii U's screens.
#include <coreinit/time.h>
#include <gx2/state.h>

#include "game.h"
#include "gx/gx.h"
#include "gx/target.h"
#include "gx/textures.h"
#include "home.h"
#include "log.h"
#include "script.h"
#include "sound/ax.h"
#include "sound/mixer.h"
#include "sound/output.h"
#include "stop.h"

static uint32_t frames;
static void *before, *after;

uint32_t video_frame_count(void) { return frames; }

static int open, black = 1;
void g_VIInit(void) { GX2Init(0); open = 1; }
void video_close(void) {
  if (open) target_close(), GX2Shutdown();
  open = 0;
}
void g_VISetBlack(int on) { black = on; }

static void pause_point(void) {
  home_point();
  if (stop_asked()) video_close();  // By the thread that opened it.
  stop_point();
}

void video_draw_point(void) {
  if (!home_late()) return;
  log_line("home: the game wants to draw");
  pause_point();
}

void g_VIWaitForRetrace(void) {
  pause_point();
  target_swap(black);
  frames++;
  script_frame(frames);
  if (before) game_enter(before, frames, 0);
  if (after) game_enter(after, frames, 0);
  if (frames % 60 == 0) {  // The work on the picture, on average for the frames since the last time.
    static OSTime last;
    OSTime now = OSGetTime();
    double whole = OSTicksToMicroseconds(now - last) / 60000.0, drawing = OSTicksToMicroseconds(target_work.drawing) / 60000.0;
    double screens = OSTicksToMicroseconds(target_work.screens) / 60000.0, flushes = OSTicksToMicroseconds(memory_ticks) / 60000.0;
    log_line("time %.2f ms a frame: %.2f the game and us (%.2f of it memory), %.2f the picture chip, %.2f waiting for the screens", whole, whole - drawing - screens, flushes, drawing, screens);
    last = now, target_work = (TargetWork){0}, memory_ticks = 0;
    log_line("frame %lu, cpu %.2f ms, draws %lu, vertices %lu, textures %lu KB", (unsigned long)frames, OSTicksToMicroseconds(gx_work.ticks) / 60000.0,
             (unsigned long)gx_work.draws / 60, (unsigned long)gx_work.vertices / 60, (unsigned long)textures_held() / 1024);
    gx_work = (GxWork){0};
    SoundWork sound = sound_work();
    log_line("sound %.3f ms a block, at worst %.2f, blocks %lu, voices %lu, late %lu, astray %lu", sound.blocks ? OSTicksToMicroseconds(sound.ticks) / 1000.0 / sound.blocks : 0,
             OSTicksToMicroseconds(sound.worst) / 1000.0, (unsigned long)sound.blocks, (unsigned long)sound.most_voices, (unsigned long)output_late(), (unsigned long)mixer_astray());
  }
}

void *g_VISetPreRetraceCallback(void *callback) { void *old = before; before = callback; return old; }
void *g_VISetPostRetraceCallback(void *callback) { void *old = after; after = callback; return old; }
int g_VIGetNextField(void) { return (int)(frames & 1); }
int g_VIGetTvFormat(void) { return 0; }  // NTSC
int g_VIGetScanMode(void) { return 2; }  // Progressive

// The picture goes to the screens in GXCopyDisp, and is shown at the next retrace.
void g_VIConfigure(void) {}
void g_VISetNextFrameBuffer(void) {}
void g_VIFlush(void) {}
