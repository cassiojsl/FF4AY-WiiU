// Files from the internet. Everything that comes is checked by whoever asks: the console has no list of certificates we could go by.
#pragma once
#include <stdint.h>

int fetch_open(void);  // 0 without a connection.
// Up to `room` bytes. How many came, or -1. `stop` is looked at all along.
int32_t fetch(const char *address, void *to, uint32_t room, const volatile int *stop);
void fetch_close(void);
