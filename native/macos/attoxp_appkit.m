/* AppKit adapter: AttoXP nodes as real NSStackView, NSTextField and NSButton. */
#import <Cocoa/Cocoa.h>
#include "attoxp_app.h"
#include "attoxp_smoke.h"
#include "attoxp_wire_v1.h"
#include "../shared/attoxp_drain_epoch.h"

static axp_app *g_app;
static axp_drain_epoch g_epoch = AXP_DRAIN_EPOCH_INIT;
static NSView *g_views[AXP_UI_MAX_NODES + 1u];
static NSWindow *g_window;

@interface AXPButton : NSButton
@property(nonatomic) axp_ui_handle_v1 pressToken;
@end
@implementation AXPButton
@end

@interface AXPTarget : NSObject <NSApplicationDelegate, NSWindowDelegate>
- (void)pressed:(AXPButton *)sender;
@end

static AXPTarget *g_target;

static NSString *ns(const char *text) { return [NSString stringWithUTF8String:text] ?: @""; }

static int is_ui(void *ctx) { (void)ctx; return [NSThread isMainThread]; }

static void post_drain(void *ctx, axp_app *app) {
  (void)ctx;
  axp_drain_ticket ticket;
  /* Snapshot before posting; passing the raw pointer as a future authority
   * would let a retired callback drain a newly allocated app at same address. */
  if (!axp_drain_snapshot(&g_epoch, (uintptr_t)app, &ticket)) return;
  dispatch_async(dispatch_get_main_queue(), ^{
    if (g_app && axp_drain_accepts(&g_epoch, ticket, (uintptr_t)g_app))
      axp_app_drain(g_app);
  });
}

static axp_ui_result create_node(void *ctx, uint32_t id, uint32_t kind, uint32_t parent,
                                 const char *text, const axp_ui_handle_v1 *token) {
  (void)ctx;
  NSView *view;
  switch (kind) {
    case AXP_NODE_COLUMN:
    case AXP_NODE_ROW: {
      NSStackView *stack = [[NSStackView alloc] init];
      stack.orientation = kind == AXP_NODE_COLUMN ? NSUserInterfaceLayoutOrientationVertical
                                                  : NSUserInterfaceLayoutOrientationHorizontal;
      stack.alignment = kind == AXP_NODE_COLUMN ? NSLayoutAttributeLeading : NSLayoutAttributeCenterY;
      stack.spacing = 12;
      view = stack;
      break;
    }
    case AXP_NODE_TEXT:
      view = [NSTextField labelWithString:ns(text)];
      break;
    case AXP_NODE_BUTTON: {
      AXPButton *button = [AXPButton buttonWithTitle:ns(text) target:g_target action:@selector(pressed:)];
      button.pressToken = *token;
      view = button;
      break;
    }
    default:
      return AXP_UI_UNSUPPORTED;
  }
  g_views[id] = view;
  if (parent == 0) {
    NSView *content = g_window.contentView;
    view.translatesAutoresizingMaskIntoConstraints = NO;
    [content addSubview:view];
    [NSLayoutConstraint activateConstraints:@[
      [view.topAnchor constraintEqualToAnchor:content.topAnchor constant:24],
      [view.leadingAnchor constraintEqualToAnchor:content.leadingAnchor constant:24],
      [view.trailingAnchor constraintLessThanOrEqualToAnchor:content.trailingAnchor constant:-24],
    ]];
  } else {
    [(NSStackView *)g_views[parent] addArrangedSubview:view];
  }
  return AXP_UI_OK;
}

static axp_ui_result set_text(void *ctx, uint32_t id, const char *text) {
  (void)ctx;
  NSView *view = g_views[id];
  if ([view isKindOfClass:[NSButton class]]) ((NSButton *)view).title = ns(text);
  else if ([view isKindOfClass:[NSTextField class]]) ((NSTextField *)view).stringValue = ns(text);
  else return AXP_UI_UNSUPPORTED;
  return AXP_UI_OK;
}

static axp_ui_result remove_node(void *ctx, uint32_t id) {
  (void)ctx;
  [g_views[id] removeFromSuperview];
  g_views[id] = nil;
  return AXP_UI_OK;
}

static void quarantined(void *ctx, axp_ui_result why) {
  (void)ctx;
  NSTextField *label = [NSTextField labelWithString:[NSString stringWithFormat:@"This app stopped (error %d).", why]];
  label.frame = NSMakeRect(24, 24, 320, 24);
  [g_window.contentView addSubview:label];
}

static int smoke_ready(void *ctx) {
  (void)ctx;
  return g_window.isVisible && g_views[1].window == g_window;
}

static int smoke_press(void *ctx, uint32_t node) {
  (void)ctx;
  if (node > AXP_UI_MAX_NODES || ![g_views[node] isKindOfClass:[AXPButton class]] || g_views[node].window == nil) return 0;
  [(AXPButton *)g_views[node] performClick:nil];
  return 1;
}

static int smoke_read(void *ctx, uint32_t node, char *out, size_t capacity) {
  (void)ctx;
  if (node > AXP_UI_MAX_NODES || g_views[node].window == nil) return 0;
  NSView *view = g_views[node];
  NSString *text = nil;
  if ([view isKindOfClass:[NSButton class]]) text = ((NSButton *)view).title;
  else if ([view isKindOfClass:[NSTextField class]]) text = ((NSTextField *)view).stringValue;
  if (!text) return 0;
  return [text getCString:out maxLength:capacity encoding:NSUTF8StringEncoding];
}

/* Renders the content view itself, so no screen-recording permission is needed. */
static void write_screenshot(NSString *path) {
  NSView *content = g_window.contentView;
  NSBitmapImageRep *rep = [content bitmapImageRepForCachingDisplayInRect:content.bounds];
  [content cacheDisplayInRect:content.bounds toBitmapImageRep:rep];
  NSData *png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
  [png writeToFile:path atomically:YES];
}

@implementation AXPTarget {
  axp_smoke _smoke;
  axp_smoke_driver _driver;
  NSTimer *_timer;
}

- (void)pressed:(AXPButton *)sender {
  axp_app_press(g_app, sender.pressToken);
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app {
  (void)app;
  return YES;
}

- (void)applicationWillTerminate:(NSNotification *)note {
  (void)note;
  if (!g_app) return;
  axp_app *retiring = g_app;
  g_app = NULL; /* revoke queued dispatch callbacks before destroying */
  axp_drain_retire(&g_epoch, (uintptr_t)retiring);
  axp_app_close(retiring);
  for (uint32_t id = AXP_UI_MAX_NODES; id >= 1; --id) {
    [g_views[id] removeFromSuperview];
    g_views[id] = nil;
  }
  axp_app_destroy(retiring);
}

- (void)smokeTick:(NSTimer *)timer {
  const axp_smoke_status status = axp_smoke_tick(&_smoke, g_app, &_driver);
  if (status == AXP_SMOKE_RUNNING) return;
  [timer invalidate];
  char line[512];
  axp_smoke_report(&_smoke, g_app, "macos", line, sizeof line);
  puts(line);
  fflush(stdout);
  const char *shot = getenv("AXP_SCREENSHOT");
  if (shot) write_screenshot(ns(shot));
  [NSApp stop:nil];
  exit(status == AXP_SMOKE_PASS ? 0 : 1);
}

- (void)applicationDidFinishLaunching:(NSNotification *)note {
  (void)note;
  const axp_adapter_v1 adapter = {
      sizeof adapter, 0, NULL, is_ui, post_drain, create_node, set_text, remove_node, NULL, quarantined,
  };
  g_window = [[NSWindow alloc]
      initWithContentRect:NSMakeRect(200, 200, 480, 320)
                styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable
                  backing:NSBackingStoreBuffered
                    defer:NO];
  g_window.title = @"AttoXP";
  g_window.delegate = self;
  g_window.releasedWhenClosed = NO;
  const axp_ui_result created = axp_app_create(axp_guest_linked(), &adapter, &g_app);
  axp_ui_result started = created;
  if (created == AXP_UI_OK) {
    started = axp_drain_bind(&g_epoch, (uintptr_t)g_app)
                  ? axp_app_start(g_app) : AXP_UI_BAD_ARGUMENT;
    if (started != AXP_UI_OK) {
      axp_app *retiring = g_app;
      g_app = NULL;
      axp_drain_retire(&g_epoch, (uintptr_t)retiring);
      axp_app_close(retiring);
      axp_app_destroy(retiring);
    }
  }
  [g_window makeKeyAndOrderFront:nil];
  [NSApp activateIgnoringOtherApps:YES];
  if (started != AXP_UI_OK) {
    fprintf(stderr, "AXP_SMOKE FAIL start status=%d\n", started);
    if (getenv("AXP_SMOKE")) exit(1);
    return;
  }
  if (getenv("AXP_SMOKE")) {
    _driver = (axp_smoke_driver){NULL, smoke_press, smoke_read, smoke_ready};
    axp_smoke_begin(&_smoke, axp_smoke_linked());
    _timer = [NSTimer scheduledTimerWithTimeInterval:0.02
                                              target:self
                                            selector:@selector(smokeTick:)
                                            userInfo:nil
                                             repeats:YES];
  }
}
@end

int main(void) {
  @autoreleasepool {
    NSApplication *app = [NSApplication sharedApplication];
    app.activationPolicy = NSApplicationActivationPolicyRegular;
    g_target = [[AXPTarget alloc] init];
    app.delegate = g_target;
    [app run];
  }
  return 0;
}
