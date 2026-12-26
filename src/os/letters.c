// Free letters, as those of the Wii are not in the game: the ones made for Dolphin from Droid Sans (font/LICENSE), or the pixel ones
// of tools/make_font.py (font/PIXEL-LICENSE, font/CLASSIC-LICENSE).
#include "letters.h"

#include <stdlib.h>

#include "settings.h"

__asm__(".section .rodata\n.balign 4\nwestern:\n.incbin \"src/os/font/western.bin\"\nwestern_end:\n.balign 4\npixel:\n.incbin \"src/os/font/pixel.bin\"\npixel_end:\n.balign 4\nclassic:\n.incbin \"src/os/font/classic.bin\"\nclassic_end:\n.balign 4\nlarge:\n.incbin \"src/os/font/sharp.bin\"\n.balign 4\n.previous");
extern const uint8_t western[], western_end[], pixel[], pixel_end[], classic[], classic_end[], large[];

const uint8_t *letters(uint32_t *bytes) {
  if (settings_classic()) return *bytes = classic_end - classic, classic;
  *bytes = settings_pixel() ? pixel_end - pixel : western_end - western;
  return settings_pixel() ? pixel : western;
}

static uint32_t word(const uint8_t *at) { return (uint32_t)at[0] << 24 | at[1] << 16 | at[2] << 8 | at[3]; }

static uint8_t *unpack(const uint8_t *from) {
  uint32_t done = 0, mask = 0, left = 0;
  const uint8_t *masks = from + 16, *links = from + word(from + 8), *plain = from + word(from + 12);
  uint32_t size = word(from + 4);
  uint8_t *to = malloc(size);
  while (to && done < size) {
    if (!left) mask = word(masks), masks += 4, left = 32;
    if (mask >> --left & 1) {
      to[done++] = *plain++;
      continue;
    }
    uint32_t link = links[0] << 8 | links[1], count = link >> 12 ? (link >> 12) + 2 : *plain++ + 0x12u;
    links += 2;
    for (; count && done < size; count--, done++) to[done] = to[done - (link & 0xfff) - 1];
  }
  return to;
}

uint8_t *letters_unpack(void) {
  uint32_t bytes;
  return unpack(letters(&bytes));
}

uint8_t *letters_unpack_large(void) { return unpack(large); }
