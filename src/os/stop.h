// Leaving the application: the game's threads never end by themselves, so they are parked before what they use goes away.
#pragma once
#include <stdint.h>

int stop_asked(void);
void stop_point(void);                 // Called by the game's threads now and then. Doesn't return once a stop is asked for.
int stop_wait(uint32_t milliseconds);  // Asks, and waits for a thread to be parked. 0 if none was in time.
