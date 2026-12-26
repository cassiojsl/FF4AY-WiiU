#include "load/lz.h"

#include <stdlib.h>

enum { MOST = 32 << 20 };

uint8_t *lz_decompress(const uint8_t *data, uint32_t size, uint32_t *out_size) {
  const uint8_t *end = data + size;
  if (size < 8 || data[0] != 0x11) return 0;
  uint32_t total = data[1] | data[2] << 8 | (uint32_t)data[3] << 16, done = 0;
  data += 4;
  if (!total) total = data[0] | data[1] << 8 | data[2] << 16 | (uint32_t)data[3] << 24, data += 4;
  if (!total || total > MOST) return 0;
  uint8_t *out = malloc(total);
  if (!out) return 0;
  while (done < total) {
    if (data >= end) goto damaged;
    uint32_t flags = *data++;
    for (int bit = 7; bit >= 0 && done < total; bit--) {
      if (!(flags >> bit & 1)) {
        if (data >= end) goto damaged;
        out[done++] = *data++;
        continue;
      }
      if (end - data < 2) goto damaged;
      uint32_t kind = data[0] >> 4, count;
      if (kind > 1) count = kind + 1;
      else if (!kind) count = ((data[0] & 15) << 4 | data[1] >> 4) + 0x11, data++;
      else {
        if (end - data < 3) goto damaged;
        count = ((data[0] & 15) << 12 | data[1] << 4 | data[2] >> 4) + 0x111, data += 2;
      }
      if (end - data < 2) goto damaged;
      uint32_t back = ((data[0] & 15) << 8 | data[1]) + 1;
      data += 2;
      if (back > done || count > total - done) goto damaged;
      for (; count; count--, done++) out[done] = out[done - back];
    }
  }
  *out_size = total;
  return out;
damaged:
  free(out);
  return 0;
}
