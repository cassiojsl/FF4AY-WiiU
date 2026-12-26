// Runs in Cemu by itself: mixes the cases tests/test_mixer.py left on the SD card and writes what came out.
#include <coreinit/time.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <whb/proc.h>
#include <whb/sdcard.h>

#include "log.h"
#include "sound/mixer.h"

// A case: blocks, bytes of samples, the voice with places counted from the first sample, the samples, all in multiples of 16, as frames of ADPCM are of 8.
static uint8_t *load(const char *path, uint32_t *size) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  fseek(f, 0, SEEK_END), *size = (uint32_t)ftell(f), rewind(f);
  uint8_t *data = memalign(64, *size);
  if (fread(data, 1, *size, f) != *size) data = 0;
  fclose(f);
  return data;
}

static void place(uint16_t half[2], const Voice *voice, const uint8_t *samples) {
  uint32_t base = (uint32_t)samples;
  base = voice->format == FORMAT_ADPCM ? base * 2 : voice->format == FORMAT_PCM16 ? base / 2 : base;
  uint32_t sum = ((uint32_t)half[0] << 16 | half[1]) + base;
  half[0] = (uint16_t)(sum >> 16), half[1] = (uint16_t)sum;
}

static void time_it(Voice *voice) {
  static Voice many[32];
  static int32_t left[MIXER_FRAME], right[MIXER_FRAME];
  for (int i = 0; i < 32; i++) many[i] = *voice;
  OSTime start = OSGetTime();
  for (int block = 0; block < 200; block++) {
    mixer_start(left, right);
    for (int i = 0; i < 32; i++) mixer_voice(&many[i], left, right);
  }
  log_line("32 voices: %.3f ms a block", OSTicksToMicroseconds(OSGetTime() - start) / 200000.0);
}

int main(void) {
  WHBProcInit();
  log_open();
  char path[128];
  uint32_t size = 0;
  snprintf(path, sizeof path, "%s/ff4tay-mixer.bin", WHBGetSdCardMountPath());
  uint8_t *data = load(path, &size);
  snprintf(path, sizeof path, "%s/ff4tay-mixer-out.bin", WHBGetSdCardMountPath());
  FILE *out = fopen(path, "wb");
  if (data && out) {
    mixer_open();
    mixer_allow(data, size);
    static int32_t left[MIXER_FRAME], right[MIXER_FRAME];
    static int16_t finished[2 * MIXER_FRAME];
    for (uint8_t *at = data; at < data + size;) {
      uint32_t blocks = ((uint32_t *)at)[0], bytes = ((uint32_t *)at)[1], timed = ((uint32_t *)at)[2];
      Voice *voice = (Voice *)(at + 16);
      const uint8_t *samples = at + 16 + sizeof *voice;
      place(voice->loop, voice, samples), place(voice->end, voice, samples), place(voice->at, voice, samples);
      if (timed) time_it(voice);
      for (uint32_t i = 0; i < blocks; i++) {
        mixer_start(left, right);
        mixer_voice(voice, left, right);
        fwrite(left, 1, sizeof left, out), fwrite(right, 1, sizeof right, out);
      }
      fwrite(voice, 1, sizeof *voice, out);
      at += 16 + sizeof *voice + bytes;
    }
    for (int i = 0; i < MIXER_FRAME; i++) left[i] = 1000 * (i - 48), right[i] = 20000;
    mixer_finish(left, right, 0x8000, 0x8000, finished), fwrite(finished, 1, sizeof finished, out);
    mixer_finish(left, right, 0, 0x8000, finished), fwrite(finished, 1, sizeof finished, out);
    log_line("astray %lu", (unsigned long)mixer_astray());
  }
  if (out) fclose(out);
  log_line("mixer: %s", data && out ? "done" : "no cases");
  while (WHBProcIsRunning()) {}
  log_close();
  WHBProcShutdown();
  return 0;
}
