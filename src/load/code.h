// Code that was not there when the program was started.
#pragma once
#include <stdint.h>

// Copies code to where it will run, inside this program. Returns 0 if the system did not let it.
int code_write(void *to, const void *from, uint32_t bytes);
