// What src/script.c calls of the rest of the port, none of which key_test does.
#include <stdint.h>
int folder_full;
void target_capture(const char *path) { (void)path; }
void target_hurry(void) {}
void record_start(uint32_t seconds) { (void)seconds; }
