#include "load/wad.h"

#include <coreinit/mutex.h>
#include <malloc.h>
#include <stdlib.h>
#include <mbedtls/aes.h>
#include <mbedtls/sha1.h>
#include <stdio.h>
#include <string.h>

enum { BLOCK = 0x10000, KEPT = 6, HEADER = 0x20, TICKET = 0x2A4, TITLE = 0x1E4, ENTRY = 36, MOST = 512 };

typedef struct {
  uint32_t index, size, at;  // Where in the WAD.
  uint8_t hash[20];
} Content;

// A piece of a content, decrypted. What the game reads in small steps comes from here.
typedef struct {
  uint32_t place, block, used;  // The content by its place in the list.
  uint8_t *data;
} Kept;

struct Wad {
  FILE *file;
  uint64_t title;
  uint8_t ticket_key[16];
  mbedtls_aes_context aes;
  OSMutex mutex;
  uint32_t count, clock;
  Content *contents;
  Kept kept[KEPT];
  uint8_t *raw;  // As in the WAD.
  uint8_t tail[16];  // The last bytes of the piece read last, as in the WAD: the next one starts from them.
  uint32_t tail_place, tail_block;
};

static uint32_t up(uint32_t size) { return (size + 63) & ~63u; }
static uint32_t number(const uint8_t *at) { return (uint32_t)at[0] << 24 | at[1] << 16 | at[2] << 8 | at[3]; }

static int read_at(FILE *file, uint32_t offset, void *out, uint32_t bytes) { return !fseek(file, offset, SEEK_SET) && fread(out, 1, bytes, file) == bytes; }

void wad_close(Wad *wad) {
  if (!wad) return;
  if (wad->file) fclose(wad->file);
  for (int i = 0; i < KEPT; i++) free(wad->kept[i].data);
  mbedtls_aes_free(&wad->aes);
  free(wad->contents), free(wad->raw), free(wad);
}

Wad *wad_open(const char *path, uint64_t *is, const char **why) {
  uint8_t header[HEADER], ticket[TICKET], *title = 0;
  *is = 0;
  Wad *wad = calloc(1, sizeof *wad);
  *why = "no memory";
  if (!wad) return 0;
  mbedtls_aes_init(&wad->aes), OSInitMutex(&wad->mutex);
  wad->file = fopen(path, "rb");
  *why = "can't be opened";
  if (!wad->file) goto failed;
  setvbuf(wad->file, 0, _IONBF, 0);
  *why = "cut short";
  fseek(wad->file, 0, SEEK_END);
  uint64_t size = ftell(wad->file);
  if (!read_at(wad->file, 0, header, sizeof header)) goto failed;
  *why = "not a WAD";
  if (memcmp(header + 4, "Is", 2) && memcmp(header + 4, "ib", 2)) goto failed;
  uint32_t sizes[5];  // Header, certificates, revoked ones, ticket, list of the contents.
  static const uint8_t places[5] = {0, 8, 12, 16, 20};
  for (int i = 0; i < 5; i++) {
    sizes[i] = number(header + places[i]);
    if (sizes[i] > 0x100000) goto failed;
  }
  uint32_t at = up(sizes[0]) + up(sizes[1]) + up(sizes[2]);
  if (sizes[0] < HEADER || sizes[3] < TICKET || sizes[4] < TITLE) goto failed;
  *why = "no memory";
  title = malloc(sizes[4]);
  if (!title) goto failed;
  *why = "cut short";
  if (!read_at(wad->file, at, ticket, sizeof ticket)) goto failed;
  at += up(sizes[3]);
  if (!read_at(wad->file, at, title, sizes[4])) goto failed;
  at += up(sizes[4]);
  *why = "not a WAD";
  wad->title = *is = (uint64_t)number(title + 0x18C) << 32 | number(title + 0x190);
  wad->count = title[0x1DE] << 8 | title[0x1DF];
  if (!wad->count || wad->count > MOST || TITLE + wad->count * ENTRY > sizes[4]) goto failed;
  memcpy(wad->ticket_key, ticket + 0x1BF, 16);
  *why = "no memory";
  wad->contents = calloc(wad->count, sizeof *wad->contents);
  wad->raw = memalign(64, BLOCK);
  if (!wad->contents || !wad->raw) goto failed;
  *why = "cut short";
  uint64_t place = at;
  for (uint32_t i = 0; i < wad->count; i++) {
    const uint8_t *entry = title + TITLE + i * ENTRY;
    Content *content = &wad->contents[i];
    content->index = entry[4] << 8 | entry[5], content->size = number(entry + 12), content->at = place;
    memcpy(content->hash, entry + 16, 20);
    if (number(entry + 8) || content->size > 0x40000000 || place + ((content->size + 15) & ~15u) > size) goto failed;
    place += up(content->size);
  }
  wad->tail_block = 0xFFFFFFFF;
  for (int i = 0; i < KEPT; i++) wad->kept[i].place = 0xFFFFFFFF;
  free(title);
  return wad;
failed:
  free(title), wad_close(wad);
  return 0;
}

uint64_t wad_title(const Wad *wad) { return wad->title; }
uint32_t wad_count(const Wad *wad) { return wad->count; }
uint32_t wad_index(const Wad *wad, uint32_t place) { return wad->contents[place].index; }

int wad_unlock(Wad *wad, const uint8_t common_key[16]) {
  uint8_t key[16], vector[16] = {0};
  for (int i = 0; i < 8; i++) vector[i] = wad->title >> (56 - i * 8);
  int ok = !mbedtls_aes_setkey_dec(&wad->aes, common_key, 128) && !mbedtls_aes_crypt_cbc(&wad->aes, MBEDTLS_AES_DECRYPT, 16, vector, wad->ticket_key, key) &&
           !mbedtls_aes_setkey_dec(&wad->aes, key, 128);
  memset(key, 0, sizeof key);
  return ok;
}

static int place_of(const Wad *wad, uint32_t index) {
  for (uint32_t i = 0; i < wad->count; i++) {
    if (wad->contents[i].index == index) return i;
  }
  return -1;
}

int32_t wad_size(const Wad *wad, uint32_t index) {
  int place = place_of(wad, index);
  return place < 0 ? -1 : (int32_t)wad->contents[place].size;
}

static const uint8_t *block_of(Wad *wad, uint32_t place, uint32_t block) {
  Kept *oldest = wad->kept;
  for (Kept *k = wad->kept; k < wad->kept + KEPT; k++) {
    if (k->place == place && k->block == block) return k->used = ++wad->clock, k->data;
    if (k->used < oldest->used) oldest = k;
  }
  const Content *content = &wad->contents[place];
  uint32_t offset = block * BLOCK, left = ((content->size + 15) & ~15u) - offset, bytes = left < BLOCK ? left : BLOCK;
  uint8_t vector[16] = {0};
  if (!oldest->data && !(oldest->data = memalign(64, BLOCK))) return 0;
  oldest->place = 0xFFFFFFFF;
  if (!block) vector[0] = content->index >> 8, vector[1] = content->index;
  else if (wad->tail_place == place && wad->tail_block == block - 1) memcpy(vector, wad->tail, 16);
  else if (!read_at(wad->file, content->at + offset - 16, vector, 16)) return 0;
  if (!read_at(wad->file, content->at + offset, wad->raw, bytes)) return 0;
  memcpy(wad->tail, wad->raw + bytes - 16, 16), wad->tail_place = place, wad->tail_block = block;
  if (mbedtls_aes_crypt_cbc(&wad->aes, MBEDTLS_AES_DECRYPT, bytes, vector, wad->raw, oldest->data)) return 0;
  oldest->place = place, oldest->block = block, oldest->used = ++wad->clock;
  return oldest->data;
}

int wad_read(Wad *wad, uint32_t index, uint32_t offset, void *out, uint32_t bytes) {
  int place = place_of(wad, index);
  if (place < 0) return -1;
  uint32_t size = wad->contents[place].size, done = 0;
  if (offset >= size) return 0;
  if (bytes > size - offset) bytes = size - offset;
  OSLockMutex(&wad->mutex);
  while (done < bytes) {
    uint32_t within = (offset + done) % BLOCK, part = BLOCK - within < bytes - done ? BLOCK - within : bytes - done;
    const uint8_t *data = block_of(wad, place, (offset + done) / BLOCK);
    if (!data) break;
    memcpy((uint8_t *)out + done, data + within, part);
    done += part;
  }
  OSUnlockMutex(&wad->mutex);
  return done || !bytes ? (int)done : -1;
}

int wad_check(Wad *wad, uint32_t index) {
  int place = place_of(wad, index);
  uint8_t hash[20], *part = place < 0 ? 0 : malloc(BLOCK);
  if (!part) return 0;
  uint32_t size = wad->contents[place].size, at = 0;
  mbedtls_sha1_context sha;
  mbedtls_sha1_init(&sha), mbedtls_sha1_starts_ret(&sha);
  while (at < size) {
    int got = wad_read(wad, index, at, part, BLOCK);
    if (got <= 0) break;
    mbedtls_sha1_update_ret(&sha, part, got), at += got;
  }
  mbedtls_sha1_finish_ret(&sha, hash), mbedtls_sha1_free(&sha), free(part);
  return at == size && !memcmp(hash, wad->contents[place].hash, 20);
}
