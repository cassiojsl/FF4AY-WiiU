// The port's log: the console of Cemu and ff4tay.log on the SD card, where ff4tay-before.log is that of the run before.
#pragma once
#include <stdarg.h>

void log_open(void);
void log_close(void);
void log_line(const char *format, ...) __attribute__((format(printf, 1, 2)));
void log_text(const char *format, va_list arguments);
