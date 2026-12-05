#include "../include/attoxp_desktop_preflight.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
  axp_desktop_window w={1,2,3,4,0,1};
  axp_desktop_request q={1,2,3,4,0,12,1,1,1};
  assert(axp_desktop_preflight(&w,&q)==AXP_D_PREFLIGHT_ONLY);
  q.on_platform_ui_thread=0;
  assert(axp_desktop_preflight(&w,&q)==AXP_D_WRONG_THREAD);
  q.on_platform_ui_thread=1; q.generation=3;
  assert(axp_desktop_preflight(&w,&q)==AXP_D_STALE);
  q.generation=4; q.actor=5;
  assert(axp_desktop_preflight(&w,&q)==AXP_D_OWNER);
  q.actor=3; q.actor_capability_valid=0;
  assert(axp_desktop_preflight(&w,&q)==AXP_D_DENIED);
  q.actor_capability_valid=1; q.payload_bytes=65537;
  assert(axp_desktop_preflight(&w,&q)==AXP_D_QUOTA);
  q.payload_bytes=12; q.expected_revision=1;
  assert(axp_desktop_preflight(&w,&q)==AXP_D_REVISION);
  q.expected_revision=0;
  assert(axp_desktop_render(&q)==AXP_D_UNSUPPORTED_RENDERER);
  assert(axp_desktop_admit_event(&w,&q)==AXP_D_PREFLIGHT_ONLY);
  q.expected_revision=1;
  assert(axp_desktop_admit_event(&w,&q)==AXP_D_REVISION);
  q.expected_revision=0; q.actor_capability_valid=0;
  assert(axp_desktop_admit_event(&w,&q)==AXP_D_DENIED);
  q.actor_capability_valid=1; q.on_platform_ui_thread=0;
  assert(axp_desktop_admit_event(&w,&q)==AXP_D_WRONG_THREAD);
  q.on_platform_ui_thread=1;
  q.on_platform_ui_thread=0;
  assert(axp_desktop_close(&w,&q)==AXP_D_WRONG_THREAD);
  assert(w.alive);
  q.on_platform_ui_thread=1; q.actor=30;
  assert(axp_desktop_close(&w,&q)==AXP_D_OWNER);
  assert(w.alive);
  q.actor=3; q.generation=5;
  assert(axp_desktop_close(&w,&q)==AXP_D_STALE);
  assert(w.alive);
  q.generation=4; q.actor_capability_valid=0;
  assert(axp_desktop_close(&w,&q)==AXP_D_DENIED);
  assert(w.alive);
  q.actor_capability_valid=1; q.expected_revision=2;
  assert(axp_desktop_close(&w,&q)==AXP_D_REVISION);
  assert(w.alive);
  q.expected_revision=0;
  assert(axp_desktop_close(&w,&q)==AXP_D_PREFLIGHT_ONLY);
  assert(axp_desktop_preflight(&w,&q)==AXP_D_STALE);
  assert(axp_desktop_close(&w,&q)==AXP_D_STALE);
  puts("desktop host preflight: PASS (NOT a native desktop adapter)");
  return 0;
}
