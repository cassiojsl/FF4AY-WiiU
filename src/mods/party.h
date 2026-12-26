// The button Minus, which the game has no use for in towns, caves and battles.
#pragma once
#include <stdint.h>

int minus_pressed(void);  // In this very frame. It is then used up.
extern uint32_t party_join;  // Only for the tests: a bit for each of the first 32 characters who can join wherever the party is.
