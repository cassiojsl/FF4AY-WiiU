#include "shadow.h"

#include <coreinit/spinlock.h>
#include <malloc.h>
#include <string.h>

#include "log.h"

typedef struct Entry {
  struct Entry *next;
  const void *key;
  enum ShadowKind kind;
  uint32_t size;
} Entry;

enum { BUCKETS = 256, HEADER = 32 };
static Entry *buckets[BUCKETS];
static OSSpinLock lock;

static Entry *find(Entry *entry, const void *key, enum ShadowKind kind, uint32_t size) {
  while (entry && (entry->key != key || entry->kind != kind || entry->size < size)) entry = entry->next;
  return entry;
}

// Memory is taken and the object set up outside the lock, as both may wait for another thread. If two threads make the
// same object, the first one in the list stays.
void *shadow(const void *key, enum ShadowKind kind, uint32_t size, void (*set_up)(void *)) {
  Entry **bucket = &buckets[((uint32_t)key >> 2 ^ (uint32_t)key >> 10) % BUCKETS];
  OSUninterruptibleSpinLock_Acquire(&lock);
  Entry *entry = find(*bucket, key, kind, size);
  OSUninterruptibleSpinLock_Release(&lock);
  if (entry) return (uint8_t *)entry + HEADER;

  Entry *made = memalign(32, HEADER + size);
  if (!made) {
    log_line("panic: no memory for a system object");
    return 0;
  }
  memset(made, 0, HEADER + size);
  made->key = key, made->kind = kind, made->size = size;
  if (set_up) set_up((uint8_t *)made + HEADER);
  OSUninterruptibleSpinLock_Acquire(&lock);
  entry = find(*bucket, key, kind, size);
  if (!entry) made->next = *bucket, *bucket = made;
  OSUninterruptibleSpinLock_Release(&lock);
  if (entry) free(made);
  return (uint8_t *)(entry ? entry : made) + HEADER;
}
