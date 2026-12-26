// A voice as the Wii's sound chip knew it. The game's library fills these in, and reads back where each one is.
#pragma once
#include <stddef.h>
#include <stdint.h>

enum { FORMAT_ADPCM = 0, FORMAT_PCM16 = 10, FORMAT_PCM8 = 25 };
enum { RATE_FILTERED = 0, RATE_LINEAR = 1, RATE_SAME = 2 };       // How a voice comes to 32 kHz.
enum { MIX_LEFT = 1, MIX_RIGHT = 2, MIX_RAMP = 4 };               // In mix_on[1]
typedef struct { uint16_t volume; int16_t delta; } VoiceVolume;  // 0x8000 is 1. The delta is for each sample.

// Halves, because the numbers of 32 bits are not aligned. Places are in half bytes for ADPCM, samples for PCM of 16 bits, bytes for 8.
typedef struct {
  uint16_t next[2], self[2];
  uint16_t rate_type, rate_filter;
  uint16_t mix_on[2];
  uint16_t running, stream;
  VoiceVolume left, right, other_mixes[10];
  uint16_t delay_on, delay[6];
  int16_t last_left, last_aux_left[3], last_right, last_others[7];  // What was last added to each mix, to fade from if it is cut.
  VoiceVolume envelope;
  uint16_t loops, format, loop[2], end[2], at[2];
  int16_t coefficients[16];
  uint16_t gain, scale;
  int16_t before[2];
  uint16_t rate[2], fraction;
  int16_t history[4];
  uint16_t loop_scale;
  int16_t loop_before[2];
  uint16_t low_pass;
  int16_t low_pass_last;
  uint16_t low_pass_new, low_pass_old;
  uint16_t biquad_on, rest[62];
} Voice;

#define AT(field, place) _Static_assert(offsetof(Voice, field) == place, #field)
_Static_assert(sizeof(Voice) == 0x140, "size");
AT(rate_type, 0x08); AT(mix_on, 0x0C); AT(running, 0x10); AT(left, 0x14); AT(delay_on, 0x44); AT(last_left, 0x52); AT(last_right, 0x5A);
AT(envelope, 0x6A); AT(loops, 0x6E); AT(at, 0x7A); AT(coefficients, 0x7E); AT(scale, 0xA0); AT(rate, 0xA6); AT(loop_scale, 0xB4);
AT(low_pass, 0xBA); AT(biquad_on, 0xC2);
#undef AT
