#include "output.h"

#include <coreinit/cache.h>
#include <coreinit/interrupts.h>
#include <coreinit/semaphore.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <sndcore2/core.h>
#include <sndcore2/voice.h>
#include <string.h>

#include "log.h"
#include "record.h"

enum { BLOCKS = 8, AHEAD = 6, RING = BLOCKS * OUTPUT_BLOCK, STACK_SIZE = 0x8000 };
enum { PLAYING, FALLING, RESTING, RISING };
static int16_t ring[2][RING] __attribute__((aligned(64)));
static uint8_t stack[STACK_SIZE] __attribute__((aligned(32)));
static OSThread thread;
static OSSemaphore wake;
static AXVoice *voices[2];
static void (*next_block)(int16_t *);
static volatile uint32_t played, made;  // Blocks
static volatile uint32_t late;
static volatile int open, pause_wanted;
static volatile int state;
static uint32_t last_offset, part;  // Samples: where the voice was, and how much of a block it has played.

static void set_volume(uint16_t volume, int16_t delta) {
  AXVoiceVeData data = {volume, delta};
  for (int i = 0; i < 2; i++) AXSetVoiceVe(voices[i], &data);
}

static void set_state(AXVoiceState to) {
  for (int i = 0; i < 2; i++) AXSetVoiceState(voices[i], to);
}

// Every 3 ms, by the sound system.
static void frame(void) {
  if (!open) return;
  AXVoiceOffsets offsets;
  AXGetVoiceOffsets(voices[0], &offsets);
  uint32_t before = played;
  part += (offsets.currentOffset + RING - last_offset) % RING;
  uint32_t now = before + part / OUTPUT_BLOCK;
  part %= OUTPUT_BLOCK;
  played = now;
  last_offset = offsets.currentOffset;
  for (uint32_t block = before; block < now; block++) {  // Nothing is heard twice if the next is not made in time.
    for (int i = 0; i < 2; i++) {
      int16_t *at = &ring[i][block % BLOCKS * OUTPUT_BLOCK];
      memset(at, 0, OUTPUT_BLOCK * 2), DCStoreRange(at, OUTPUT_BLOCK * 2);
    }
  }
  const int16_t step = 0x8000 / OUTPUT_BLOCK;
  if (state == PLAYING && pause_wanted) set_volume(0x8000, -step), state = FALLING;
  else if (state == FALLING) set_volume(0, 0), set_state(AX_VOICE_STATE_STOPPED), state = RESTING;
  else if (state == RESTING && !pause_wanted) set_volume(0, step), set_state(AX_VOICE_STATE_PLAYING), state = RISING;
  else if (state == RISING) set_volume(0x8000, 0), state = PLAYING;
  OSSignalSemaphore(&wake);
}

static int run(int argc, void *argv) {
  (void)argc, (void)argv;
  static int16_t block[2 * OUTPUT_BLOCK];
  while (open) {
    uint32_t at = played;
    if (made <= at && made) late += at + 1 - made, made = at + 1;
    if (made >= at + AHEAD || pause_wanted) {
      OSWaitSemaphore(&wake);
      continue;
    }
    next_block(block);
    record_block(block, OUTPUT_BLOCK);
    uint32_t to = made % BLOCKS * OUTPUT_BLOCK;
    for (int i = 0; i < OUTPUT_BLOCK; i++) ring[0][to + i] = block[2 * i], ring[1][to + i] = block[2 * i + 1];
    DCStoreRange(&ring[0][to], OUTPUT_BLOCK * 2), DCStoreRange(&ring[1][to], OUTPUT_BLOCK * 2);
    made++;
    OSSleepTicks(OSMicrosecondsToTicks(300));  // If several are due: the game's threads need a turn after each to follow the music.
  }
  return 0;
}

int output_open(void (*next)(int16_t *), int silent) {
  if (open) return 1;
  if (!AXIsInit()) {
    AXInitParams params = {.renderer = AX_INIT_RENDERER_32KHZ, .pipeline = AX_INIT_PIPELINE_SINGLE};
    AXInitWithParams(&params);
  }
  for (int i = 0; i < 2; i++) voices[i] = AXAcquireVoice(31, 0, 0);
  if (!voices[0] || !voices[1]) {
    log_line("panic: no voices for the sound");
    return 0;
  }
  memset(ring, 0, sizeof ring), DCStoreRange(ring, sizeof ring);
  for (int i = 0; i < 2; i++) {
    AXVoiceBegin(voices[i]);
    AXSetVoiceType(voices[i], 0);
    AXVoiceOffsets offsets = {.dataType = AX_VOICE_FORMAT_LPCM16, .loopingEnabled = AX_VOICE_LOOP_ENABLED, .loopOffset = 0, .endOffset = RING - 1, .currentOffset = 0, .data = ring[i]};
    AXSetVoiceOffsets(voices[i], &offsets);
    AXVoiceSrc rate = {.ratio = 0x10000};
    AXSetVoiceSrc(voices[i], &rate);
    AXSetVoiceSrcType(voices[i], AX_VOICE_SRC_TYPE_NONE);
    AXVoiceDeviceMixData mix[6] = {0};  // The left voice to the left, the right to the right, of each screen.
    mix[i].bus[0].volume = silent ? 0 : 0x8000;
    AXSetVoiceDeviceMix(voices[i], AX_DEVICE_TYPE_TV, 0, mix);
    AXSetVoiceDeviceMix(voices[i], AX_DEVICE_TYPE_DRC, 0, mix);
    AXVoiceEnd(voices[i]);
  }
  next_block = next, played = made = late = 0, last_offset = part = 0, state = PLAYING, open = 1;
  OSInitSemaphore(&wake, 0);
  if (!OSCreateThread(&thread, run, 0, 0, stack + STACK_SIZE, STACK_SIZE, 0, OS_THREAD_ATTRIB_AFFINITY_CPU1)) return open = 0;
  OSSetThreadName(&thread, "sound");
  set_volume(0x8000, 0), set_state(AX_VOICE_STATE_PLAYING);
  AXRegisterAppFrameCallback(frame);
  OSResumeThread(&thread);
  return 1;
}

void output_pause(int on) { pause_wanted = on; }
int output_rests(void) { return !open || state == RESTING; }

void output_close(void) {
  static volatile int closing;  // The game may close it itself, just when it is told to end.
  int enabled = OSDisableInterrupts(), mine = open && !closing;
  if (mine) closing = 1;
  OSRestoreInterrupts(enabled);
  if (!mine) return;
  if (!pause_wanted) pause_wanted = 1, OSSleepTicks(OSMillisecondsToTicks(12));  // Down, not cut.
  open = 0;
  OSSignalSemaphore(&wake);
  OSJoinThread(&thread, 0);
  AXDeregisterAppFrameCallback(frame);
  set_state(AX_VOICE_STATE_STOPPED);
  for (int i = 0; i < 2; i++) AXFreeVoice(voices[i]);
  AXQuit();
  pause_wanted = 0, closing = 0;
}

uint32_t output_late(void) { return late; }
