#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "../native/shared/attoxp_drain_epoch.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "DRAIN_EPOCH_FAIL line=%d expr=%s\n", __LINE__, #x); exit(1); } } while (0)

static axp_drain_epoch e = AXP_DRAIN_EPOCH_INIT;
static void *wrong_thread_probe(void *unused) {
  (void)unused;
  for (unsigned i = 0; i < 10000; ++i) {
    axp_drain_ticket token = {0, 0};
    if (axp_drain_snapshot(&e, (uintptr_t)0x1234, &token))
      CHECK(axp_drain_accepts(&e, token, (uintptr_t)0x1234));
  }
  return NULL;
}

int main(void) {
  axp_drain_ticket token = {0, 0};
  CHECK(!axp_drain_snapshot(&e, (uintptr_t)0x1234, &token));
  CHECK(!axp_drain_bind(&e, (uintptr_t)0));
  CHECK(axp_drain_bind(&e, (uintptr_t)0x1234));
  CHECK(!axp_drain_bind(&e, (uintptr_t)0x2345));
  CHECK(!axp_drain_snapshot(&e, (uintptr_t)0x2345, &token));
  CHECK(axp_drain_snapshot(&e, (uintptr_t)0x1234, &token));
  CHECK(axp_drain_accepts(&e, token, (uintptr_t)0x1234));
  CHECK(!axp_drain_accepts(&e, token, (uintptr_t)0x2345));
  CHECK(!axp_drain_retire(&e, (uintptr_t)0x2345));
  CHECK(axp_drain_accepts(&e, token, (uintptr_t)0x1234));
  CHECK(axp_drain_retire(&e, (uintptr_t)0x1234));
  CHECK(!axp_drain_retire(&e, (uintptr_t)0x1234));
  CHECK(!axp_drain_accepts(&e, token, (uintptr_t)0x1234));
  const axp_drain_ticket old = token;
  CHECK(axp_drain_bind(&e, (uintptr_t)0x1234));
  CHECK(!axp_drain_accepts(&e, old, (uintptr_t)0x1234));
  CHECK(axp_drain_snapshot(&e, (uintptr_t)0x1234, &token));
  CHECK(token.generation != old.generation);
  CHECK(axp_drain_retire(&e, (uintptr_t)0x1234));
  for (unsigned i = 0; i < 20000; ++i) {
    const axp_drain_ticket expired = token;
    CHECK(axp_drain_bind(&e, (uintptr_t)0x1234));
    CHECK(!axp_drain_accepts(&e, expired, (uintptr_t)0x1234));
    CHECK(axp_drain_snapshot(&e, (uintptr_t)0x1234, &token));
    CHECK(axp_drain_accepts(&e, token, (uintptr_t)0x1234));
    CHECK(axp_drain_retire(&e, (uintptr_t)0x1234));
    CHECK(!axp_drain_accepts(&e, token, (uintptr_t)0x1234));
  }
  axp_drain_epoch exhaustion = AXP_DRAIN_EPOCH_INIT;
  atomic_store(&exhaustion.generation, UINT64_MAX - 1);
  CHECK(axp_drain_bind(&exhaustion, (uintptr_t)0x1234));
  CHECK(axp_drain_snapshot(&exhaustion, (uintptr_t)0x1234, &token));
  CHECK(axp_drain_retire(&exhaustion, (uintptr_t)0x1234));
  CHECK(!axp_drain_bind(&exhaustion, (uintptr_t)0x1234));
  CHECK(!axp_drain_accepts(&exhaustion, token, (uintptr_t)0x1234));
  CHECK(axp_drain_bind(&e, (uintptr_t)0x1234));
  pthread_t thread;
  CHECK(pthread_create(&thread, NULL, wrong_thread_probe, NULL) == 0);
  CHECK(pthread_join(thread, NULL) == 0);
  CHECK(axp_drain_retire(&e, (uintptr_t)0x1234));
  puts("ATTOXP_DESKTOP_DRAIN_EPOCH_PASS cycles=20000");
  return 0;
}
