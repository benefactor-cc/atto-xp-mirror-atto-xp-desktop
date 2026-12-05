#ifndef ATTOXP_DESKTOP_PREFLIGHT_H
#define ATTOXP_DESKTOP_PREFLIGHT_H
/* Portable host-only M1 reference; does not open or mutate OS windows. */
#include <stdint.h>
typedef enum {
  AXP_D_PREFLIGHT_ONLY=0, AXP_D_INVALID=1, AXP_D_STALE=2,
  AXP_D_OWNER=3, AXP_D_WRONG_THREAD=4, AXP_D_QUOTA=5,
  AXP_D_REVISION=6, AXP_D_DENIED=7, AXP_D_UNSUPPORTED_RENDERER=8
} axp_desktop_status;
typedef struct {
  uint64_t app;
  uint64_t window;
  uint64_t actor;
  uint64_t generation;
  uint64_t revision;
  int alive;
} axp_desktop_window;
typedef struct {
  uint64_t app;
  uint64_t window;
  uint64_t actor;
  uint64_t generation;
  uint64_t expected_revision;
  uint32_t payload_bytes;
  uint32_t operation_count;
  int on_platform_ui_thread;  /* only trusted adapter can assert this */
  int actor_capability_valid;
} axp_desktop_request;
axp_desktop_status axp_desktop_preflight(const axp_desktop_window *window,
                                         const axp_desktop_request *request);
/* Closing must be an authorized UI-thread operation, never a raw pointer command. */
axp_desktop_status axp_desktop_close(axp_desktop_window *window,
                                      const axp_desktop_request *request);
/* Read-only event check: queued window callbacks must be revalidated on delivery.
 * A successful result is admission only, never evidence of OS rendering. */
axp_desktop_status axp_desktop_admit_event(const axp_desktop_window *window,
                                           const axp_desktop_request *request);
axp_desktop_status axp_desktop_render(const axp_desktop_request *request);
#endif
