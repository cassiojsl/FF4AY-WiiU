// What the game says, and how it ends.
#include <coreinit/thread.h>
#include <coreinit/time.h>

#include "game.h"
#include "home.h"
#include "log.h"
#include "stop.h"

static void __attribute__((noreturn)) halt(void) {
  for (;;) {
    home_point();
    stop_point();
    OSSleepTicks(OSMillisecondsToTicks(10));
  }
}

void g_OSReport(const char *format, ...) {
  va_list arguments;
  va_start(arguments, format);
  log_text(format, arguments);
  va_end(arguments);
}

void g_OSVReport(const char *format, va_list arguments) { log_text(format, arguments); }

void g_OSPanic(const char *file, int line, const char *format, ...) {
  va_list arguments;
  log_line("panic: %s:%d", file, line);
  va_start(arguments, format);
  log_text(format, arguments);
  va_end(arguments);
  halt();
}

void g_PPCHalt(void) { log_line("panic: the game halted"); halt(); }
void g_exit(int code) { log_line("panic: exit(%d)", code); halt(); }
void g_OSRestart(uint32_t code) { log_line("the game asks to restart (%lu)", (unsigned long)code); halt(); }
void g_OSShutdownSystem(void) { log_line("the game asks to turn off"); home_leave(); halt(); }
void g_OSReturnToMenu(void) { log_line("the game asks for the Wii Menu"); home_leave(); halt(); }
void g_fn_800BAC04(void) { log_line("the game asks for the Wii's data management"); home_leave(); halt(); }  // OSReturnToDataManager
