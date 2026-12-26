#include "record.h"

#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <whb/sdcard.h>

#include "log.h"

enum { RATE = 32000 };
static int16_t *kept;
static uint32_t room;
static volatile uint32_t held, on;

void record_start(uint32_t seconds) {
  if (on || !(kept = malloc(seconds * RATE * 4))) {
    log_line("panic: can't record");
    return;
  }
  room = seconds * RATE, held = 0, on = 1;
  log_line("recording %lu s", (unsigned long)seconds);
}

void record_block(const int16_t *block, uint32_t samples) {
  if (!on || held == room) return;
  uint32_t now = held;
  if (samples > room - now) samples = room - now;
  memcpy(kept + 2 * now, block, samples * 4);
  held = now + samples;
}

static void put(uint8_t *at, uint32_t value) {
  for (int i = 0; i < 4; i++) at[i] = (uint8_t)(value >> 8 * i);
}

void record_tick(void) {
  if (!on || held < room) return;
  uint8_t head[44] = "RIFF....WAVEfmt \20\0\0\0\1\0\2\0........\4\0\20\0data";
  put(head + 4, 36 + room * 4), put(head + 24, RATE), put(head + 28, RATE * 4), put(head + 40, room * 4);
  char path[128];
  snprintf(path, sizeof path, "%s/ff4tay-sound.wav", WHBGetSdCardMountPath());
  for (uint32_t i = 0; i < room * 2; i++) kept[i] = (int16_t)__builtin_bswap16((uint16_t)kept[i]);
  FILE *file = fopen(path, "wb");
  int good = file && fwrite(head, 1, sizeof head, file) == sizeof head && fwrite(kept, 4, room, file) == room;
  if (file) fclose(file);
  free(kept), on = 0;
  log_line(good ? "recorded" : "panic: the recording was not written");
}
