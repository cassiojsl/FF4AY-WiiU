// The Wii's sound library, which stays, over our mixer in the place of the sound chip.
#pragma once
#include <stdint.h>

typedef struct { uint64_t ticks, worst; uint32_t blocks, most_voices; } SoundWork;
SoundWork sound_work(void);  // Since the last time it was asked.
