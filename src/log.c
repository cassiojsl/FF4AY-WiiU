#include "log.h"

#include <coreinit/debug.h>
#include <coreinit/mutex.h>
#include <stdio.h>
#include <string.h>
#include <whb/sdcard.h>

static FILE *file;
static OSMutex mutex;

void log_open(void) {
  OSInitMutex(&mutex);
  if (!WHBMountSdCard()) return;
  char path[256], before[256];
  snprintf(path, sizeof path, "%s/ff4tay.log", WHBGetSdCardMountPath());
  snprintf(before, sizeof before, "%s/ff4tay-before.log", WHBGetSdCardMountPath());
  remove(before), rename(path, before);  // Who sees the game stop opens it again: what tells why is in the log of the run before.
  file = fopen(path, "w");
}

void log_close(void) {
  log_line("log closed");
  OSLockMutex(&mutex);
  if (file) fclose(file);
  file = 0;
  OSUnlockMutex(&mutex);
  WHBUnmountSdCard();
}

// Written out at once, as the last line before a crash is the one that matters.
void log_text(const char *format, va_list arguments) {
  static char line[1024];
  OSLockMutex(&mutex);
  vsnprintf(line, sizeof line, format, arguments);
  size_t length = strlen(line);
  const char *end = length && line[length - 1] == '\n' ? "" : "\n";
  OSReport("%s%s", line, end);
  if (file) {
    fprintf(file, "%s%s", line, end);
    fflush(file);
  }
  OSUnlockMutex(&mutex);
}

void log_line(const char *format, ...) {
  va_list arguments;
  va_start(arguments, format);
  log_text(format, arguments);
  va_end(arguments);
}
