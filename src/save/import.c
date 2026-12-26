// data.bin: a header with the save's banner, a second one, and the files, each with its name, size and IV in the clear and its
// contents encrypted with a key all Wiis share. What comes last is the Wii's signature, which nothing here depends on.
#include "import.h"

#include <mbedtls/aes.h>
#include <mbedtls/md5.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "folder.h"
#include "log.h"

enum { HEADER = 0xF0C0, BANNER = 0x20, ENTRY = 0x80, BLOCK = 0x40, SIGNATURE = 0x3C0, LARGEST = 0x7000, SAVES = 15, NAMES = SAVES + 3, MOST = 64 };
static const char title[] = "\0\1\0\1WF4E", mark[] = FOLDER_HOME "/importing";

static uint32_t word(const uint8_t *at) { return (uint32_t)at[0] << 24 | at[1] << 16 | at[2] << 8 | at[3]; }

static const char *name_of(int i, uint32_t *size) {  // Those the game has. The last is in the header, not among the files.
  static char name[16];
  *size = i < SAVES ? LARGEST : i == SAVES ? 0x3C00 : i == SAVES + 1 ? 0x200 : 0;
  if (i >= SAVES) return i == SAVES ? "savesus.bin" : i == SAVES + 1 ? "system.bin" : "banner.bin";
  snprintf(name, sizeof name, "save%d.bin", i);
  return name;
}

static const char *in(const char *folder, const char *name) {
  static char path[96];
  snprintf(path, sizeof path, "%s/%s", folder, name);
  return path;
}

static int is_empty(const uint8_t *data, uint32_t size) {
  while (size && !data[size - 1]) size--;
  return !size;
}

static void decrypt(const uint8_t key[16], const uint8_t iv[16], uint8_t *data, uint32_t size) {
  mbedtls_aes_context aes;
  uint8_t chain[16];
  memcpy(chain, iv, 16);
  mbedtls_aes_init(&aes), mbedtls_aes_setkey_dec(&aes, key, 128);
  mbedtls_aes_crypt_cbc(&aes, MBEDTLS_AES_DECRYPT, size, chain, data, data);
  mbedtls_aes_free(&aes);
}

static int put(const char *name, const uint8_t *data, uint32_t size) {
  FILE *file = folder_file(in("/tmp", name), "wb");
  int whole = file && fwrite(data, 1, size, file) == size;
  if (file && fclose(file)) whole = 0;
  return whole;
}

static int is_marked(void) {
  FILE *file = folder_file(mark, "rb");
  return file ? fclose(file), 1 : 0;
}

int import_wanted(void) {
  if (!folder_ready()) return 0;
  if (is_marked()) return 1;  // One was cut short.
  FILE *file;
  uint8_t *data = malloc(LARGEST);
  int none = data != 0;
  for (int i = 0; none && i <= SAVES; i++) {
    uint32_t size, there = 0;
    file = folder_file(in(FOLDER_HOME, name_of(i, &size)), "rb");
    if (!file) continue;
    there = fread(data, 1, LARGEST, file);
    none = !ferror(file) && is_empty(data, there);  // The game makes them all, empty, the first time.
    fclose(file);
  }
  free(data);
  return none;
}

static const char *banner(FILE *file, const uint8_t key[16], uint8_t *data) {
  static const uint8_t iv[16] = {0x21, 0x67, 0x12, 0xe6, 0xaa, 0x1f, 0x68, 0x9f, 0x95, 0xc5, 0xa2, 0x23, 0x24, 0xdc, 0x6a, 0x98};
  static const uint8_t blank[16] = {0x0e, 0x65, 0x37, 0x81, 0x99, 0xbe, 0x45, 0x17, 0xab, 0x06, 0xec, 0x22, 0x45, 0x1a, 0x57, 0x93};
  uint8_t said[16], is[16];
  if (fread(data, 1, HEADER, file) != HEADER) return "it is cut short";
  decrypt(key, iv, data, HEADER);
  memcpy(said, data + 14, 16), memcpy(data + 14, blank, 16);
  if (mbedtls_md5_ret(data, HEADER, is) || memcmp(said, is, 16)) return "it is damaged";
  if (memcmp(data, title, 8)) return "it is of another game";
  uint32_t size = word(data + 8);
  if (size > HEADER - BANNER) return "it is damaged";
  return put("banner.bin", data + BANNER, size) ? 0 : "the SD card can't be written to";
}

static const char *files(FILE *file, const uint8_t key[16], uint8_t *data, uint32_t *got) {
  if (fread(data, 1, ENTRY, file) != ENTRY) return "it is cut short";
  uint32_t count = word(data + 0xc);
  if (word(data) != 0x70 || word(data + 4) != 0x426B0001 || count > MOST) return "it is damaged";
  if (memcmp(data + 0x60, title, 8)) return "it is of another game";
  int something = 0;
  for (uint32_t i = 0; i < count; i++) {
    uint8_t iv[16];
    char name[0x41] = "";
    if (fread(data, 1, ENTRY, file) != ENTRY) return "it is cut short";
    if (word(data) != 0x03adf17e) return "it is damaged";
    uint32_t size = word(data + 4), right = 0;
    int which = 0;
    if (data[10] == 2 && !size) continue;  // A folder: the game has none.
    memcpy(name, data + 11, 0x40), memcpy(iv, data + 0x50, 16);
    while (which < NAMES - 1 && strcmp(name, name_of(which, &right))) which++;
    if (which == NAMES - 1 || data[10] != 1 || size != right || *got >> which & 1) return "it has files the game does not";
    uint32_t room = (size + BLOCK - 1) / BLOCK * BLOCK;
    if (fread(data, 1, room, file) != room) return "it is cut short";
    decrypt(key, iv, data, room);
    something |= which <= SAVES && !is_empty(data, size);
    if (!put(name, data, size)) return "the SD card can't be written to";
    *got |= 1u << which;
  }
  if (fread(data, 1, SIGNATURE, file) != SIGNATURE) return "it is cut short";
  return something ? 0 : "there is no saved game in it";
}

static const char *put_in_place(uint32_t got) {
  FILE *file = folder_file(mark, "wb");
  if (!file) return "the SD card can't be written to";
  if (fclose(file)) return "the SD card can't be written to";
  for (int i = 0; i < NAMES; i++) {
    uint32_t size;
    if (got >> i & 1 && !folder_replace(name_of(i, &size))) return "the SD card can't be written to";
  }
  return folder_delete(mark) ? 0 : "the SD card can't be written to";
}

void import_drop(void) { folder_delete(mark); }

int import_wii_save(const char *path, const uint8_t sd_key[16], const char **why) {
  FILE *file = fopen(path, "rb");
  uint8_t *data = malloc(HEADER);
  uint32_t got = 1u << (NAMES - 1), size;
  *why = !file ? "it can't be read" : !data ? "there is no memory for it" : banner(file, sd_key, data);
  if (!*why) *why = files(file, sd_key, data, &got);
  int ready = !*why;
  if (ready) *why = put_in_place(got);
  if (file) fclose(file);
  free(data);
  if (*why) {
    for (int i = 0; i < NAMES; i++) folder_delete(in("/tmp", name_of(i, &size)));
  }
  log_line("save: %s%s", *why ? "the Wii's was not taken: " : "taken from the Wii's", *why ? *why : "");
  return !*why ? 1 : ready && is_marked() ? IMPORT_HALF : 0;
}
