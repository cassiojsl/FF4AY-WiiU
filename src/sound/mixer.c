#include "mixer.h"

#include <math.h>
#include <string.h>

enum { TAPS = 4, PHASES = 128, MOST_AREAS = 4 };
static int16_t filters[3][PHASES][TAPS];  // 0x4000 is 1.
static struct { uint32_t start, end; } areas[MOST_AREAS];
static int area_count;
static uint32_t astray;

static inline int32_t clamp16(int32_t value) { return value < -32768 ? -32768 : value > 32767 ? 32767 : value; }
static inline uint32_t join(const uint16_t half[2]) { return (uint32_t)half[0] << 16 | half[1]; }

// Between the second and the third of four samples: a windowed sinc. The first filters are for voices that lose samples on the
// way to 32 kHz, and hold back what would come out as other notes.
void mixer_open(void) {
  static const float widths[3] = {0.5f, 0.8f, 1};
  const float pi = 3.14159265f;
  for (int f = 0; f < 3; f++) {
    for (int p = 0; p < PHASES; p++) {
      float taps[TAPS], sum = 0;
      for (int t = 0; t < TAPS; t++) {
        float away = (p + 0.5f) / PHASES + 1 - t, x = pi * away * widths[f], w = pi * away / 2;
        taps[t] = (fabsf(x) < 1e-4f ? 1 : sinf(x) / x) * (fabsf(w) < 1e-4f ? 1 : fabsf(away) >= 2 ? 0 : sinf(w) / w);
        sum += taps[t];
      }
      for (int t = 0; t < TAPS; t++) filters[f][p][t] = (int16_t)lrintf(taps[t] / sum * 0x4000);
    }
  }
}

void mixer_allow(const void *start, uint32_t size) {
  if (area_count < MOST_AREAS) areas[area_count].start = (uint32_t)start, areas[area_count++].end = (uint32_t)start + size;
}

uint32_t mixer_astray(void) { return astray; }

void mixer_start(int32_t left[MIXER_FRAME], int32_t right[MIXER_FRAME]) {
  memset(left, 0, MIXER_FRAME * sizeof *left), memset(right, 0, MIXER_FRAME * sizeof *right);
}

typedef struct {
  Voice *voice;
  uint32_t at, end;
  int format, running;
  int32_t before[2], c[2], scale;
} Reader;

static void take_scale(Reader *r, uint16_t scale) {
  const int16_t *pair = &r->voice->coefficients[2 * (scale >> 4 & 7)];
  r->voice->scale = scale, r->c[0] = pair[0], r->c[1] = pair[1], r->scale = 1 << (scale & 15);
}

// Whether the next `samples` are all in memory where samples may be. Asked once for a block, not for each.
static int allowed(const Reader *r, uint32_t samples) {
  uint32_t last = r->at + (r->format == FORMAT_ADPCM ? samples + samples / 7 + 18 : samples);
  if (r->end - r->at < last - r->at) last = r->end;  // It will not pass its end. If that lies behind, it counts as very far.
  uint32_t from = r->at, to = last;
  if (r->format == FORMAT_ADPCM) from = (from & ~15u) / 2, to /= 2;
  if (r->format == FORMAT_PCM16) from *= 2, to = to * 2 + 1;
  for (int i = 0; i < area_count; i++) {
    if (from >= areas[i].start && to < areas[i].end && to >= from) return 1;
  }
  return 0;
}

static void check(Reader *r, uint32_t samples) {
  if (allowed(r, samples)) return;
  r->running = 0;
  astray++;
}

static void at_end(Reader *r, uint32_t left) {
  Voice *v = r->voice;
  if (!v->loops) {
    r->running = 0;
    return;
  }
  r->at = join(v->loop);
  if (r->format == FORMAT_ADPCM) {
    take_scale(r, v->loop_scale);
    if (!v->stream) r->before[0] = v->loop_before[0], r->before[1] = v->loop_before[1];
  }
  check(r, left);
}

// `left` is how many more this block may take.
static inline int32_t next(Reader *r, uint32_t left) {
  if (!r->running) return 0;
  int32_t sample;
  if (r->format == FORMAT_ADPCM) {
    if (!(r->at & 15)) take_scale(r, *(const uint8_t *)(r->at / 2)), r->at += 2;
    int32_t byte = *(const int8_t *)(r->at / 2);
    int32_t nibble = r->at & 1 ? (int32_t)((uint32_t)byte << 28) >> 28 : byte >> 4;
    sample = clamp16((nibble * r->scale * 2048 + 1024 + r->c[0] * r->before[0] + r->c[1] * r->before[1]) >> 11);
    r->before[1] = r->before[0], r->before[0] = sample;
  } else if (r->format == FORMAT_PCM16) {
    sample = *(const int16_t *)(r->at * 2);
  } else {
    sample = *(const int8_t *)r->at * 256;
  }
  if (r->at++ == r->end) at_end(r, left);
  return sample;
}

static void read_block(Voice *v, int32_t out[MIXER_FRAME]) {
  uint32_t rate = v->rate_type == RATE_SAME ? 0x10000 : join(v->rate), fraction = v->fraction;
  uint32_t left = (uint32_t)(((uint64_t)rate * MIXER_FRAME + fraction) >> 16);
  Reader r = {.voice = v, .at = join(v->at), .end = join(v->end), .format = v->format, .running = 1, .before = {v->before[0], v->before[1]}};
  if (r.format == FORMAT_ADPCM) take_scale(&r, v->scale);
  if (left) check(&r, left);
  int32_t a = v->history[0], b = v->history[1], c = v->history[2], d = v->history[3];
  const int16_t (*filter)[TAPS] = filters[v->rate_filter < 3 ? v->rate_filter : 2];
  for (int i = 0; i < MIXER_FRAME; i++) {
    if (v->rate_type == RATE_SAME) {
      a = b, b = c, c = d;
      out[i] = d = next(&r, --left);
      continue;
    }
    for (fraction += rate; fraction >= 0x10000 && r.running; fraction -= 0x10000) a = b, b = c, c = d, d = next(&r, --left);
    fraction &= 0xFFFF;
    if (!r.running) a = b, b = c, c = d, d = 0;  // The last ones on their way out.
    if (v->rate_type == RATE_LINEAR) {
      out[i] = c + ((d - c) * (int32_t)(fraction >> 1) >> 15);
    } else {
      const int16_t *taps = filter[fraction >> 9];
      out[i] = clamp16((a * taps[0] + b * taps[1] + c * taps[2] + d * taps[3] + 0x2000) >> 14);
    }
  }
  v->history[0] = (int16_t)a, v->history[1] = (int16_t)b, v->history[2] = (int16_t)c, v->history[3] = (int16_t)d;
  v->fraction = (uint16_t)fraction;
  v->before[0] = (int16_t)r.before[0], v->before[1] = (int16_t)r.before[1];
  v->at[0] = (uint16_t)(r.at >> 16), v->at[1] = (uint16_t)r.at;
  v->running = (uint16_t)r.running;
}

static int16_t add(const int32_t in[MIXER_FRAME], VoiceVolume *volume, int ramp, int32_t to[MIXER_FRAME]) {
  int32_t level = volume->volume, delta = ramp ? volume->delta : 0, last = 0;
  for (int i = 0; i < MIXER_FRAME; i++) {
    to[i] += last = clamp16((int32_t)((int64_t)in[i] * level >> 15));
    level = (uint16_t)(level + delta);
  }
  volume->volume = (uint16_t)level;
  return (int16_t)last;
}

void mixer_voice(Voice *v, int32_t left[MIXER_FRAME], int32_t right[MIXER_FRAME]) {
  if (v->running != 1) return;
  int32_t sound[MIXER_FRAME];
  read_block(v, sound);
  int32_t level = v->envelope.volume;
  for (int i = 0; i < MIXER_FRAME; i++) {
    sound[i] = clamp16((int32_t)((int64_t)sound[i] * level >> 15));
    level = (uint16_t)(level + v->envelope.delta);
  }
  v->envelope.volume = (uint16_t)level;
  if (v->low_pass) {
    int32_t last = v->low_pass_last;
    for (int i = 0; i < MIXER_FRAME; i++) sound[i] = last = clamp16((int32_t)(((int64_t)sound[i] * v->low_pass_new + (int64_t)last * v->low_pass_old) >> 15));
    v->low_pass_last = (int16_t)last;
  }
  int on = v->mix_on[1];
  v->last_left = on & MIX_LEFT ? add(sound, &v->left, on & MIX_RAMP, left) : 0;
  v->last_right = on & MIX_RIGHT ? add(sound, &v->right, on & MIX_RAMP, right) : 0;
}

void mixer_finish(const int32_t left[MIXER_FRAME], const int32_t right[MIXER_FRAME], uint16_t from, uint16_t to, int16_t out[2 * MIXER_FRAME]) {
  for (int i = 0; i < MIXER_FRAME; i++) {
    int32_t level = from + (to - from) * (i + 1) / MIXER_FRAME;
    out[2 * i] = (int16_t)clamp16((int32_t)((int64_t)left[i] * level >> 15));
    out[2 * i + 1] = (int16_t)clamp16((int32_t)((int64_t)right[i] * level >> 15));
  }
}
