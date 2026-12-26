#include "folder.h"

#include <dirent.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include "log.h"

enum { PATH = 160, NAME = 32, PLACE = 0x3800 };  // Two places to save in a file.
static char folder[96];
static int ready;
int folder_full;

static int is_folder(const char *path) {
  struct stat about;
  return !stat(path, &about) && S_ISDIR(about.st_mode);
}

static int is_there(const char *path) {
  struct stat about;
  return !stat(path, &about);
}

static int make(const char *path) {
  char part[PATH];
  snprintf(part, sizeof part, "%s", path);
  char *from = strstr(part, ":/");
  for (char *c = from ? from + 2 : part + 1; *c; c++) {
    if (*c != '/') continue;
    *c = 0;
    mkdir(part, 0777);  // Those that are there already, or are not ours to make, say so: the last one decides.
    *c = '/';
  }
  mkdir(part, 0777);
  return is_folder(part);
}

// Relative names are nobody's: the game deletes some before it saves, by names that on the Wii led nowhere either.
static const char *name_of(const char *wii_path, int *temporary) {
  const char *name = 0;
  *temporary = !strncmp(wii_path, "/tmp/", 5);
  if (*temporary) name = wii_path + 5;
  else if (!strncmp(wii_path, FOLDER_HOME "/", sizeof FOLDER_HOME)) name = wii_path + sizeof FOLDER_HOME;
  return name && *name && *name != '.' && !strchr(name, '/') && strlen(name) < NAME ? name : 0;
}

static int path_to(char out[PATH], const char *wii_path) {
  int temporary;
  const char *name = name_of(wii_path, &temporary);
  if (name) snprintf(out, PATH, "%s/%s%s", folder, temporary ? "tmp/" : "", name);
  return name != 0;
}

static long size_of(const char *path) {
  struct stat about;
  return stat(path, &about) ? -1 : (long)about.st_size;
}

static int same(const char *path, const char *other) {  // 0 too if either can't be read.
  static char a[512], b[512];
  FILE *one = fopen(path, "rb"), *two = fopen(other, "rb");
  int equal = one && two;
  for (size_t n = 1; equal && n;) {
    n = fread(a, 1, sizeof a, one);
    equal = fread(b, 1, sizeof b, two) == n && !memcmp(a, b, n) && !ferror(one) && !ferror(two);
  }
  if (one) fclose(one);
  if (two) fclose(two);
  return equal;
}

static int keep(const char *name) {  // 1 if there is a copy, of now or of before.
  static char data[512];
  char from[PATH], to[PATH];
  snprintf(from, sizeof from, "%s/%s", folder, name);
  for (int i = 1; i < 10; i++) {
    snprintf(to, sizeof to, i > 1 ? "%s/%s.bad%d" : "%s/%s.bad", folder, name, i);
    if (is_there(to)) {
      if (same(from, to)) return 1;
      continue;
    }
    FILE *in = fopen(from, "rb"), *out = in ? fopen(to, "wb") : 0;
    size_t n = 0;
    int whole = in && out;
    while (whole && (n = fread(data, 1, sizeof data, in))) whole = fwrite(data, 1, n, out) == n;
    if (in && ferror(in)) whole = 0;
    if (in) fclose(in);
    if (out && fclose(out)) whole = 0;
    if (out && !whole) remove(to);
    log_line("save: %s is damaged, %s", name, whole ? "a copy is kept" : "and no copy could be made");
    return whole;
  }
  log_line("save: %s is damaged, and there are nine copies of it already", name);
  return 0;
}

static int is_numbered(const char *name) { return !strncmp(name, "save", 4) && name[4] >= '0' && name[4] <= '9'; }

static long right_size(const char *name) {  // -1 for a file that has none.
  if (is_numbered(name)) return 2 * PLACE;
  return !strcmp(name, "system.bin") ? 0x200 : !strcmp(name, "savesus.bin") ? 0x3C00 : -1;
}

static void keep_odd(void) {
  char name[NAME], path[PATH];
  for (int i = -2; i < 15; i++) {
    snprintf(name, sizeof name, i == -2 ? "system.bin" : i == -1 ? "savesus.bin" : "save%d.bin", i);
    snprintf(path, sizeof path, "%s/%s", folder, name);
    long size = size_of(path);
    if (size > 0 && size != right_size(name)) keep(name);
  }
}

static int is_empty(const uint8_t *place) {
  for (int i = 0; i < PLACE; i++) if (place[i]) return 0;
  return 1;
}

static int is_whole(const uint8_t *place) {  // As the game tells, when it lists them.
  uint8_t sum = 0;
  for (int i = 1; i <= 0x1E80; i++) sum += place[i];
  return place[0] == '0' && place[PLACE - 1] == sum;
}

// Whether something would be gone that the player did not choose to save over. The game shows a place it can't read, or whose
// sum is wrong, as an empty one, and writes the file again with nothing in it.
static int loses(const char *old, const char *new, const char *name) {
  static uint8_t before[PLACE], after[PLACE];
  long size = size_of(old), right = right_size(name);
  if (size <= 0 || right < 0) return 0;
  if (size != right) return 1;
  if (!is_numbered(name)) return 0;
  FILE *one = fopen(old, "rb"), *two = fopen(new, "rb");
  int lost = !one;
  for (int i = 0; i < 2 && !lost; i++) {
    memset(after, 0, sizeof after);
    if (two) fread(after, 1, sizeof after, two);
    if (fread(before, 1, sizeof before, one) != sizeof before) lost = 1;
    else if (!is_empty(before) && memcmp(before, after, sizeof before)) lost = is_empty(after) || !is_whole(before);
  }
  if (one) fclose(one);
  if (two) fclose(two);
  return lost;
}

// The last step of folder_replace. <name>.new is whole: only folder_replace makes it, of a file that was closed.
static int finish(const char *name) {
  char new[PATH], old[PATH];
  snprintf(new, sizeof new, "%s/%s.new", folder, name);
  snprintf(old, sizeof old, "%s/%s", folder, name);
  if (is_there(old) && remove(old)) return 0;
  return !rename(new, old);
}

static void tidy(void) {
  char found[32][NAME + 4], path[PATH];
  int count = 0;
  snprintf(path, sizeof path, "%s/tmp", folder);
  DIR *directory = opendir(path);
  for (struct dirent *entry; directory && count < 32 && (entry = readdir(directory));) {
    if (*entry->d_name != '.' && strlen(entry->d_name) < sizeof *found) strcpy(found[count++], entry->d_name);
  }
  if (directory) closedir(directory);
  while (count) {
    snprintf(path, sizeof path, "%s/tmp/%s", folder, found[--count]);
    remove(path);
  }
  directory = opendir(folder);
  for (struct dirent *entry; directory && count < 32 && (entry = readdir(directory));) {
    size_t length = strlen(entry->d_name);
    if (length < 5 || length >= sizeof *found || strcmp(entry->d_name + length - 4, ".new")) continue;
    memcpy(found[count], entry->d_name, length - 4), found[count++][length - 4] = 0;
  }
  if (directory) closedir(directory);
  while (count) log_line("save: %s was half replaced, %s", found[count - 1], finish(found[count - 1]) ? "done now" : "and still is"), count--;
}

// A card whose lock is on looks like any other until something is written.
static int can_write(void) {
  static const char some[2 * PLACE];
  char path[PATH];
  snprintf(path, sizeof path, "%s/tmp/probe", folder);
  FILE *file = folder_full ? 0 : fopen(path, "wb");
  int could = file && fwrite(some, 1, sizeof some, file) == sizeof some;
  if (file && fclose(file)) could = 0;
  if (file) remove(path);
  return could;
}

int folder_open(const char *path) {
  char temporary[PATH];
  snprintf(folder, sizeof folder, "%s", path);
  snprintf(temporary, sizeof temporary, "%s/tmp", folder);
  ready = make(temporary);
  if (ready) tidy(), ready = can_write();
  if (ready) keep_odd();
  log_line("save: %s%s", folder, ready ? "" : " can't be written to");
  return ready;
}

int folder_ready(void) { return ready; }

int folder_valid(const char *wii_path) {
  int temporary;
  return name_of(wii_path, &temporary) != 0;
}

FILE *folder_file(const char *wii_path, const char *mode) {
  char path[PATH];
  return ready && path_to(path, wii_path) ? fopen(path, mode) : 0;
}

int folder_delete(const char *wii_path) {
  char path[PATH];
  return ready && path_to(path, wii_path) && !remove(path);
}

int folder_replace(const char *name) {
  char from[PATH], new[PATH];
  if (!ready) return 0;
  snprintf(from, sizeof from, "%s/tmp/%s", folder, name);
  snprintf(new, sizeof new, "%s/%s.new", folder, name);
  if (is_there(new) && !finish(name)) return 0;
  char old[PATH];
  snprintf(old, sizeof old, "%s/%s", folder, name);
  if (loses(old, from, name) && !keep(name)) return 0;  // Better not to save than to lose the only one there is.
  return !rename(from, new) && finish(name);
}

int folder_has_room(unsigned long bytes) {
  struct statvfs about;
  if (folder_full) return 0;
  if (statvfs(folder, &about) || !about.f_frsize) return 1;  // It can't tell: writing will.
  return (unsigned long long)about.f_bavail * about.f_frsize >= bytes;
}

int folder_keep(const char *name) { return keep(name); }
