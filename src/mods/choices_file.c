// The choices' file, ff4tay.ini on the SD card. A new one is written apart and then takes its place, so that one of the two is always whole.
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <whb/sdcard.h>

#include "log.h"
#include "mods/choices.h"

static char kept[16384];  // As the file is.
static int unread;        // There is one, but the card would not give it: it is not to be written over.

static void path_to(char *path, size_t size, const char *more) {
  const char *card = WHBGetSdCardMountPath();
  snprintf(path, size, "%s/ff4tay.ini%s", card ? card : "", more);
}

static int is_there(const char *path) {
  struct stat about;
  return !stat(path, &about) || errno != ENOENT;
}

void choices_save(void) {
  static char text[sizeof kept];
  char path[256], new[256];
  size_t size = choices_text(text, sizeof text);
  if (unread || !strcmp(text, kept)) return;
  path_to(path, sizeof path, ""), path_to(new, sizeof new, ".new");
  FILE *file = fopen(new, "w");
  int whole = file && fwrite(text, 1, size, file) == size;
  if (file && fclose(file)) whole = 0;
  if (whole && is_there(path)) whole = !remove(path);
  if (whole) whole = !rename(new, path);
  if (whole) strcpy(kept, text);
  else log_line("the options could not be written");
}

void choices_open(void) {
  char path[256], new[256], line[256];
  size_t size = 0;
  *kept = 0;
  choices_reset();
  path_to(path, sizeof path, ""), path_to(new, sizeof new, ".new");
  if (!is_there(path)) rename(new, path);  // The power went between the two.
  else remove(new);
  FILE *file = fopen(path, "r");
  while (file && fgets(line, sizeof line, file)) {
    choices_line(line);
    if (size + strlen(line) < sizeof kept) strcpy(kept + size, line), size += strlen(line);
  }
  unread = file ? ferror(file) : is_there(path);
  if (file) fclose(file);
  if (unread) log_line("the options could not be read");
  choices_save();  // With the lines it did not have, for the player to find and change.
  for (int i = 0; i < CHOICES; i++) log_line("%s is %d", choices[i].key, choice(i));
}
