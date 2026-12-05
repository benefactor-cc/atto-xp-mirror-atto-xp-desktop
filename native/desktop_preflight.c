#include "../include/attoxp_desktop_preflight.h"
axp_desktop_status axp_desktop_preflight(const axp_desktop_window *w,
                                         const axp_desktop_request *r) {
  if (!w || !r || !w->app || !w->window || !w->actor ||
      !w->generation) return AXP_D_INVALID;
  if (!r->on_platform_ui_thread) return AXP_D_WRONG_THREAD;
  if (!w->alive || w->generation != r->generation) return AXP_D_STALE;
  if (w->app != r->app || w->window != r->window ||
      w->actor != r->actor) return AXP_D_OWNER;
  if (!r->actor_capability_valid) return AXP_D_DENIED;
  if (!r->payload_bytes || r->payload_bytes > 65536u ||
      !r->operation_count || r->operation_count > 256u) return AXP_D_QUOTA;
  if (w->revision != r->expected_revision) return AXP_D_REVISION;
  return AXP_D_PREFLIGHT_ONLY;
}
axp_desktop_status axp_desktop_close(axp_desktop_window *w,
                                      const axp_desktop_request *r) {
  if (!w || !r || !w->app || !w->window || !w->actor || !w->generation)
    return AXP_D_INVALID;
  if (!r->on_platform_ui_thread) return AXP_D_WRONG_THREAD;
  if (!w->alive || r->generation != w->generation) return AXP_D_STALE;
  if (r->app != w->app || r->window != w->window || r->actor != w->actor)
    return AXP_D_OWNER;
  if (!r->actor_capability_valid) return AXP_D_DENIED;
  if (r->expected_revision != w->revision) return AXP_D_REVISION;
  w->alive = 0; /* fencing first; native view cleanup is platform-specific */
  return AXP_D_PREFLIGHT_ONLY;
}
axp_desktop_status axp_desktop_admit_event(const axp_desktop_window *w,
                                           const axp_desktop_request *r) {
  if (!w || !r || !w->app || !w->window || !w->actor || !w->generation)
    return AXP_D_INVALID;
  if (!r->on_platform_ui_thread) return AXP_D_WRONG_THREAD;
  if (!w->alive || w->generation != r->generation) return AXP_D_STALE;
  if (w->app != r->app || w->window != r->window ||
      w->actor != r->actor) return AXP_D_OWNER;
  if (!r->actor_capability_valid) return AXP_D_DENIED;
  if (w->revision != r->expected_revision) return AXP_D_REVISION;
  return AXP_D_PREFLIGHT_ONLY;
}
axp_desktop_status axp_desktop_render(const axp_desktop_request *r) {
  (void)r;
  return AXP_D_UNSUPPORTED_RENDERER;
}
