// What the maps being played have been given.
#pragma once
#include <stdint.h>

enum { NO_TALK, ON_FALCON, AT_CHALLENGE };
int maps_talk(void);
uint32_t maps_print(void);  // Of the last one loaded, as it came from its file.
