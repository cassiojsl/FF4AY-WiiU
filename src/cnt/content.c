#include "content.h"

#include <coreinit/atomic.h>

#include "log.h"

enum { FILES = 16 };
typedef struct {
  Wad *wad;  // 0: not open.
  uint32_t index;
  int32_t at, size;
} File;
static File files[FILES];
static Wad *game, *dlc;

static Wad **slot(uint64_t title) { return title == TITLE_GAME ? &game : title == TITLE_DLC ? &dlc : 0; }

int content_use(uint64_t title, Wad *wad) {
  Wad **place = slot(title);
  if (!place || *place) return 0;
  *place = wad;
  return 1;
}

Wad *content_wad(uint64_t title) {
  Wad **place = slot(title);
  return place ? *place : 0;
}

int content_title_exists(uint64_t title) { return content_wad(title) != 0; }

int content_open(uint64_t title, uint32_t index) {
  Wad *wad = content_wad(title);
  int32_t size = wad ? wad_size(wad, index) : -1;
  if (size < 0) {
    log_line("content %016llx/%lu: not there", (unsigned long long)title, (unsigned long)index);
    return CONTENT_MISSING;
  }
  for (int i = 0; i < FILES; i++) {
    if (!OSCompareAndSwapAtomic((volatile uint32_t *)&files[i].wad, 0, (uint32_t)wad)) continue;
    files[i].index = index, files[i].at = 0, files[i].size = size;
    log_line("content %016llx/%lu: %ld bytes", (unsigned long long)title, (unsigned long)index, (long)size);
    return i;
  }
  return CONTENT_INVALID;
}

static File *at(int file) { return file >= 0 && file < FILES && files[file].wad ? &files[file] : 0; }

int content_read(int file, void *out, uint32_t length) {
  File *f = at(file);
  int bytes = f ? wad_read(f->wad, f->index, f->at, out, length) : CONTENT_INVALID;
  if (f && bytes < 0) return log_line("content: could not be read"), CONTENT_INVALID;
  if (f) f->at += bytes;
  return bytes;
}

int content_seek(int file, int32_t offset, int from) {
  File *f = at(file);
  if (!f || from < 0 || from > 2) return CONTENT_INVALID;
  int64_t to = (int64_t)offset + (from == 1 ? f->at : from == 2 ? f->size : 0);
  if (to < 0 || to > 0x7FFFFFFF) return CONTENT_INVALID;
  return f->at = to;
}

int content_close(int file) {
  File *f = at(file);
  if (!f) return CONTENT_INVALID;
  f->wad = 0;
  return 0;
}
