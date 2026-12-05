/* Finite-product refinement of the REAL portable desktop preflight/close.
 * Not UI-thread scheduling or a working AppKit/GTK/Win32 renderer proof. */
#include "../include/attoxp_desktop_preflight.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static axp_desktop_status oracle(const axp_desktop_window *w,
                                 const axp_desktop_request *r, int closing) {
  if (!w || !r || !w->app || !w->window || !w->actor || !w->generation)
    return AXP_D_INVALID;
  if (!r->on_platform_ui_thread) return AXP_D_WRONG_THREAD;
  if (!w->alive || w->generation != r->generation) return AXP_D_STALE;
  if (w->app != r->app || w->window != r->window || w->actor != r->actor)
    return AXP_D_OWNER;
  if (!r->actor_capability_valid) return AXP_D_DENIED;
  if (!closing && (!r->payload_bytes || r->payload_bytes > 65536u ||
                   !r->operation_count || r->operation_count > 256u))
    return AXP_D_QUOTA;
  if (w->revision != r->expected_revision) return AXP_D_REVISION;
  return AXP_D_PREFLIGHT_ONLY;
}
static int failed(const char *what, unsigned long cases, int actual, int expected) {
  fprintf(stderr,"REFINEMENT_MISMATCH %s case=%lu actual=%d expected=%d\n",
          what,cases,actual,expected);
  return 1;
}
int main(void) {
  const uint32_t sizes[]={0,1,65536,65537};
  const uint32_t ops[]={0,1,256,257};
  unsigned long count=0;
  for (int malformed=0; malformed<5; ++malformed)
  for (int thread=0; thread<2; ++thread)
  for (int alive=0; alive<2; ++alive)
  for (int same_generation=0; same_generation<2; ++same_generation)
  for (int same_owner=0; same_owner<2; ++same_owner)
  for (int capability=0; capability<2; ++capability)
  for (int bytes=0; bytes<4; ++bytes)
  for (int operations=0; operations<4; ++operations)
  for (int same_revision=0; same_revision<2; ++same_revision) {
    axp_desktop_window w={1,2,3,4,5,alive};
    axp_desktop_request r={1,2,3,same_generation?4u:6u,
      same_revision?5u:7u,sizes[bytes],ops[operations],thread,capability};
    if (!same_owner)r.actor=999;
    if (malformed==1)w.app=0;
    if (malformed==2)w.window=0;
    if (malformed==3)w.actor=0;
    if (malformed==4)w.generation=0;
    const axp_desktop_window before=w;
    const axp_desktop_status expected_preflight=oracle(&w,&r,0);
    const axp_desktop_status actual_preflight=axp_desktop_preflight(&w,&r);
    ++count;
    if (actual_preflight!=expected_preflight)
      return failed("preflight",count,actual_preflight,expected_preflight);
    if (memcmp(&before,&w,sizeof(w)))
      return failed("preflight-mutated-state",count,1,0);

    /* Event delivery is read-only and does not carry a mutation batch. */
    const axp_desktop_status expected_event=oracle(&w,&r,1);
    const axp_desktop_status actual_event=axp_desktop_admit_event(&w,&r);
    ++count;
    if (actual_event!=expected_event)
      return failed("event",count,actual_event,expected_event);
    if (memcmp(&before,&w,sizeof(w)))
      return failed("event-mutated-state",count,1,0);
    const axp_desktop_status expected_close=oracle(&w,&r,1);
    const axp_desktop_status actual_close=axp_desktop_close(&w,&r);
    ++count;
    if (actual_close!=expected_close)
      return failed("close",count,actual_close,expected_close);
    const int expected_alive=expected_close==AXP_D_PREFLIGHT_ONLY?0:before.alive;
    if (w.alive!=expected_alive || w.revision!=before.revision)
      return failed("close-state",count,w.alive,expected_alive);
    if (actual_close==AXP_D_PREFLIGHT_ONLY) {
      if (axp_desktop_preflight(&w,&r)!=AXP_D_STALE)
        return failed("retired-preflight",count,0,AXP_D_STALE);
      if (axp_desktop_admit_event(&w,&r)!=AXP_D_STALE)
        return failed("retired-event",count,0,AXP_D_STALE);
      if (axp_desktop_close(&w,&r)!=AXP_D_STALE)
        return failed("retired-close",count,0,AXP_D_STALE);
    }
    if (axp_desktop_render(&r)!=AXP_D_UNSUPPORTED_RENDERER)
      return failed("renderer-unsupported",count,0,AXP_D_UNSUPPORTED_RENDERER);
  }
  if (axp_desktop_preflight(NULL,NULL)!=AXP_D_INVALID)
    return failed("null-preflight",count,0,AXP_D_INVALID);
  if (axp_desktop_admit_event(NULL,NULL)!=AXP_D_INVALID)
    return failed("null-event",count,0,AXP_D_INVALID);
  if (axp_desktop_close(NULL,NULL)!=AXP_D_INVALID)
    return failed("null-close",count,0,AXP_D_INVALID);
  printf("DESKTOP_HOST_REFINEMENT_PASS states=%lu class=HOST_ONLY\n",count);
  return 0;
}
