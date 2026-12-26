// The same as apply() of tools/recipe.py, which also says what the recipe looks like.
#include "load/fill.h"

#include <malloc.h>
#include <mbedtls/sha1.h>
#include <string.h>

#include "load/code.h"
#include "log.h"

enum { SKIP = 7, FAR = 31 };
extern const uint8_t recipe[];
extern char g__f_text[], g__e_text[], game_rodata_start[], sdata2_start[], game_data_start[], sdata_start[];

static const uint32_t masks[8] = {0x00000000, 0xFFFF0000, 0x0000FFFF, 0xFC000003, 0xFFFF0003, 0xFFE00000};
// The American version, the only one the recipe is for.
static const uint8_t dol_sha1[20] = {0xD9, 0x56, 0x26, 0xC0, 0xFD, 0x16, 0x5F, 0x12, 0x37, 0x84, 0x75, 0xA2, 0xE2, 0x96, 0x85, 0xAD, 0x0B, 0x4F, 0x6C, 0xA4};

typedef struct {
  const uint8_t *at, *end;
  uint32_t before, kind;  // Whole words up to the next marked one.
} Marks;

static void next(Marks *marks) {
  marks->before = 0;
  do {
    if (marks->at >= marks->end) {
      marks->before = 0xFFFFFFFF, marks->kind = SKIP;
      return;
    }
    uint32_t mark = *marks->at++, since = mark >> 3;
    if (since == FAR) since = marks->at[0] << 8 | marks->at[1], marks->at += 2;
    marks->before += since, marks->kind = mark & 7;
  } while (marks->kind == SKIP);
}

const char fill_other[] = "not the program the recipe is for";

const char *fill(const uint8_t *dol, uint32_t size) {
  uint8_t hash[20];
  mbedtls_sha1_ret(dol, size, hash);
  if (memcmp(hash, dol_sha1, sizeof hash)) return fill_other;
  const uint32_t *piece = (const uint32_t *)recipe;
  if (memcmp(piece, "FF4R", 4)) return "no recipe";
  uint32_t code_size = g__e_text - g__f_text, pieces = piece[1];
  uint8_t *code = memalign(0x1000, code_size);
  if (!code) return "no memory";
  memcpy(code, g__f_text, code_size);
  uint8_t *const parts[] = {code, (uint8_t *)game_rodata_start, (uint8_t *)sdata2_start, (uint8_t *)game_data_start, (uint8_t *)sdata_start};
  const uint8_t *at = recipe + 12 + pieces * 12;
  Marks marks = {at, at + piece[2 + pieces * 3], 0, 0};
  next(&marks);
  piece += 2;
  for (uint32_t i = 0; i < pieces; i++, piece += 3) {
    uint32_t bytes = piece[2];
    uint32_t *to = (uint32_t *)(parts[piece[0] >> 28] + (piece[0] & 0xFFFFFFF));
    const uint32_t *from = (const uint32_t *)(dol + piece[1]);
    for (; bytes >= 4; bytes -= 4, to++, from++) {
      if (marks.before) marks.before--, *to = *from;
      else {
        uint32_t mask = masks[marks.kind];
        *to = (*to & ~mask) | (*from & mask);
        next(&marks);
      }
    }
    if (bytes) memcpy(to, from, bytes), marks.before--;  // Never a marked one: that takes a whole word.
  }
  const char *why = code_write(g__f_text, code, code_size) ? 0 : "the system did not let the code in";
  free(code);
  if (!why) log_line("game: filled in, %lu bytes of code", (unsigned long)code_size);
  return why;
}
