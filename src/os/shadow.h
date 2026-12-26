// The Wii U's mutexes, threads and so on are larger than the Wii's, so they can't live where the game made room for its own.
// Each is kept apart, and found by the address of the game's.
#pragma once
#include <stdint.h>

enum ShadowKind { SHADOW_MUTEX, SHADOW_QUEUE, SHADOW_THREAD, SHADOW_MESSAGES, SHADOW_ALARM };

// The one of the game's object: `size` zeroed bytes that `set_up`, if any, has seen before anyone else, if it is new.
void *shadow(const void *game_object, enum ShadowKind kind, uint32_t size, void (*set_up)(void *));
