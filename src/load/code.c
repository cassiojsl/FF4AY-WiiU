#include "load/code.h"

#include <coreinit/cache.h>
#include <coreinit/dynload.h>
#include <coreinit/memorymap.h>
#include <string.h>

enum { PAGE = 0x1000 };

// The memory of a program's code can't be written by the program itself on a console. Aroma has a module that copies for it, by physical
// address. Cemu has no such module, and does not mind.
int code_write(void *to, const void *from, uint32_t bytes) {
  OSDynLoad_Module module;
  void (*copy)(uint32_t to, uint32_t from, uint32_t bytes) = 0;
  if (OSDynLoad_Acquire("homebrew_kernel", &module) == OS_DYNLOAD_OK) OSDynLoad_FindExport(module, OS_DYNLOAD_EXPORT_FUNC, "KernelCopyData", (void **)&copy);
  DCFlushRange((void *)from, bytes), DCFlushRange(to, bytes);
  if (copy) {
    for (uint32_t done = 0; done < bytes;) {  // Never across a page of either: what follows may be elsewhere.
      uint32_t a = (uint32_t)to + done, b = (uint32_t)from + done, size = PAGE - (a % PAGE > b % PAGE ? a % PAGE : b % PAGE);
      if (size > bytes - done) size = bytes - done;
      copy(OSEffectiveToPhysical(a), OSEffectiveToPhysical(b), size);
      done += size;
    }
  } else memcpy(to, from, bytes);
  DCFlushRange(to, bytes), ICInvalidateRange(to, bytes);
  return !memcmp(to, from, bytes);
}
