#ifndef ATTOXP_DRAIN_EPOCH_H
#define ATTOXP_DRAIN_EPOCH_H

/* C11, toolkit-independent authority for asynchronous UI drain messages.
 * The app allocation is owned by the UI thread. The callback obtains a value
 * ticket before posting, and the UI thread validates it before dereferencing.
 * Raw pointer equality is insufficient: malloc can reuse a retired address.
 */
#include <stdint.h>
#include <stdatomic.h>

typedef struct axp_drain_epoch {
  _Atomic(uint64_t) generation;
  _Atomic(uintptr_t) active_address;
} axp_drain_epoch;

#define AXP_DRAIN_EPOCH_INIT { ATOMIC_VAR_INIT(UINT64_C(0)), ATOMIC_VAR_INIT((uintptr_t)0) }

typedef struct axp_drain_ticket {
  uintptr_t address;
  uint64_t generation;
} axp_drain_ticket;

/* Bind and retire are UI-thread-only. Call bind after allocation, before
 * invoking guest init; retire before close/free. Never wrap the generation. */
static inline int axp_drain_bind(axp_drain_epoch *e, uintptr_t address) {
  if (!e || !address || atomic_load_explicit(&e->active_address, memory_order_acquire)) return 0;
  const uint64_t current = atomic_load_explicit(&e->generation, memory_order_relaxed);
  if (current == UINT64_MAX) return 0;
  atomic_store_explicit(&e->generation, current + UINT64_C(1), memory_order_release);
  atomic_store_explicit(&e->active_address, address, memory_order_release);
  return 1;
}

static inline int axp_drain_retire(axp_drain_epoch *e, uintptr_t address) {
  if (!e || !address || atomic_load_explicit(&e->active_address, memory_order_acquire) != address) return 0;
  atomic_store_explicit(&e->active_address, (uintptr_t)0, memory_order_release);
  return 1;
}

/* May be called by a native event producer on another thread. A concurrent
 * retire/bind can only yield a valid ticket if the complete epoch/address
 * snapshot is stable. It does not confer ownership of the C allocation. */
static inline int axp_drain_snapshot(const axp_drain_epoch *e, uintptr_t address, axp_drain_ticket *out) {
  if (!e || !address || !out) return 0;
  const uint64_t before = atomic_load_explicit(&e->generation, memory_order_acquire);
  const uintptr_t active = atomic_load_explicit(&e->active_address, memory_order_acquire);
  const uint64_t after = atomic_load_explicit(&e->generation, memory_order_acquire);
  if (before == UINT64_C(0) || before != after || active != address) return 0;
  *out = (axp_drain_ticket){address, after};
  return 1;
}

/* Invoke on UI thread immediately before calling the native runtime, while
 * no concurrent UI-thread close/free can run. Passing a current app address
 * means the callback itself never dereferences its earlier borrowed pointer. */
static inline int axp_drain_accepts(const axp_drain_epoch *e, axp_drain_ticket ticket, uintptr_t current_app) {
  if (!e || !current_app || !ticket.address || !ticket.generation || current_app != ticket.address) return 0;
  const uint64_t before = atomic_load_explicit(&e->generation, memory_order_acquire);
  const uintptr_t active = atomic_load_explicit(&e->active_address, memory_order_acquire);
  const uint64_t after = atomic_load_explicit(&e->generation, memory_order_acquire);
  return before == after && before == ticket.generation && active == current_app;
}

#endif
