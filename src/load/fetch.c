#include "load/fetch.h"

#include <curl/curl.h>
#include <nn/ac.h>
#include <string.h>

#include "log.h"

typedef struct { uint8_t *data; uint32_t size, room; } Coming;
static CURL *curl;

int fetch_open(void) {
  ACInitialize(), ACConnect();
  curl_global_init(CURL_GLOBAL_DEFAULT);
  return (curl = curl_easy_init()) != 0;
}

void fetch_close(void) {
  if (curl) curl_easy_cleanup(curl);
  curl = 0;
  curl_global_cleanup();
  ACClose(), ACFinalize();
}

static size_t take(void *data, size_t one, size_t count, void *context) {
  Coming *c = context;
  if (one * count > c->room - c->size) return 0;
  memcpy(c->data + c->size, data, one * count), c->size += one * count;
  return one * count;
}

static int stopped(void *stop, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d) {
  (void)a, (void)b, (void)c, (void)d;
  return *(const volatile int *)stop;
}

int32_t fetch(const char *address, void *to, uint32_t room, const volatile int *stop) {
  Coming coming = {to, 0, room};
  long status = 0;
  if (!curl) return -1;
  curl_easy_setopt(curl, CURLOPT_URL, address);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, take), curl_easy_setopt(curl, CURLOPT_WRITEDATA, &coming);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L), curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
  curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 200L), curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 15L);
  curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L), curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
  curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L), curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
  curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L), curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, stopped), curl_easy_setopt(curl, CURLOPT_XFERINFODATA, stop);
  CURLcode result = curl_easy_perform(curl);
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
  log_line("fetched %lu bytes, result %d, status %ld", (unsigned long)coming.size, result, status);
  return result || status != 200 ? -1 : (int32_t)coming.size;
}
