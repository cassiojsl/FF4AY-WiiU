// Changes to the game's texts, made as they are drawn or measured (text.S), so that the game's own stay as they are.
#pragma once

#include <stdint.h>

// The same text, or one good until the next call.
const char *text_for(const char *text);

void text_new_frame(void);
