// The Wii's title service, as far as the game's CNT library uses it. Files are read by content.c.
#include "content.h"
#include "game.h"
#include "gx/textures.h"

int g_ESP_InitLib(void) { return 0; }
int g_ESP_CloseLib(void) { return 0; }

// The tickets of a title: one if it is there, so that CNT goes on, or none. `views` is left as it is, as only the Wii reads it.
int g_fn_80142F28(uint64_t title, void *views, uint32_t *count) {
  (void)views;
  *count = content_title_exists(title);
  return 0;
}

int g_ES_OpenContentFile(uint32_t index) { return content_open(TITLE_GAME, index); }

int g_ES_OpenTitleContentFile(uint64_t title, const void *view, uint32_t index) {
  (void)view;
  return content_open(title, index);
}

int g_ES_ReadContentFile(int file, void *out, uint32_t length) {
  int bytes = content_read(file, out, length);
  if (bytes > 0) textures_changed(out, bytes);
  return bytes;
}
int g_ES_SeekContentFile(int file, int32_t offset, int from) { return content_seek(file, offset, from); }
int g_ES_CloseContentFile(int file) { return content_close(file); }
