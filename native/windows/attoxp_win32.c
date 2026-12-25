/* Win32 adapter: AttoXP nodes as real STATIC and BUTTON controls. Win32 has no
 * layout containers, so columns and rows are tracked here and laid out by hand. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "attoxp_app.h"
#include "attoxp_smoke.h"
#include "attoxp_wire_v1.h"
#include "../shared/attoxp_drain_epoch.h"

#define WM_AXP_DRAIN (WM_APP + 1)
#define SMOKE_TIMER 1
#define MARGIN 24
#define GAP 12
#define BUTTON_HEIGHT 32
#define TEXT_HEIGHT 24

typedef struct node {
  HWND hwnd; /* NULL for containers */
  uint32_t kind, parent;
  int width, height;
  axp_ui_handle_v1 token;
  int live;
} node;

static axp_app *g_app;
static axp_drain_epoch g_epoch = AXP_DRAIN_EPOCH_INIT;
static node g_nodes[AXP_UI_MAX_NODES + 1u];
static HWND g_window;
static DWORD g_ui_thread;
static HFONT g_font;
static axp_smoke g_smoke;
static int g_exit_code;

static int is_ui(void *ctx) { (void)ctx; return GetCurrentThreadId() == g_ui_thread; }

static void post_drain(void *ctx, axp_app *app) {
  (void)ctx;
  axp_drain_ticket ticket;
  if (!axp_drain_snapshot(&g_epoch, (uintptr_t)app, &ticket)) return;
  /* Win32 WPARAM/LPARAM are pointer-width: split the full 64-bit epoch so
   * 32-bit builds also retain the nonwrapping generation. Do not queue
   * an unowned app pointer for later dereferencing. */
  PostMessageW(g_window, WM_AXP_DRAIN,
               (WPARAM)(uint32_t)ticket.generation,
               (LPARAM)(uint32_t)(ticket.generation >> 32));
}

static int to_wide(const char *text, wchar_t *out, int capacity) {
  return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, out, capacity);
}

/* Lays out a node's children and returns the size it occupies. */
static void layout(uint32_t id, int x, int y, int *out_w, int *out_h) {
  node *n = &g_nodes[id];
  if (n->kind == AXP_NODE_TEXT || n->kind == AXP_NODE_BUTTON) {
    MoveWindow(n->hwnd, x, y, n->width, n->height, TRUE);
    *out_w = n->width;
    *out_h = n->height;
    return;
  }
  int cx = x, cy = y, w = 0, h = 0;
  for (uint32_t child = 1; child <= AXP_UI_MAX_NODES; ++child) {
    if (!g_nodes[child].live || g_nodes[child].parent != id) continue;
    int cw, ch;
    layout(child, cx, cy, &cw, &ch);
    if (n->kind == AXP_NODE_COLUMN) {
      cy += ch + GAP;
      w = cw > w ? cw : w;
      h = cy - y - GAP;
    } else {
      cx += cw + GAP;
      h = ch > h ? ch : h;
      w = cx - x - GAP;
    }
  }
  *out_w = w;
  *out_h = h;
}
static void relayout(void) {
  if (!g_nodes[1].live) return;
  int w, h;
  layout(1, MARGIN, MARGIN, &w, &h);
}

static void measure(node *n, const wchar_t *text) {
  HDC dc = GetDC(g_window);
  HGDIOBJ old = SelectObject(dc, g_font);
  SIZE size = {0, 0};
  GetTextExtentPoint32W(dc, text, (int)wcslen(text), &size);
  SelectObject(dc, old);
  ReleaseDC(g_window, dc);
  n->width = size.cx + (n->kind == AXP_NODE_BUTTON ? 32 : 4);
  n->height = n->kind == AXP_NODE_BUTTON ? BUTTON_HEIGHT : TEXT_HEIGHT;
  if (n->kind == AXP_NODE_BUTTON && n->width < 64) n->width = 64;
}

static axp_ui_result create_node(void *ctx, uint32_t id, uint32_t kind, uint32_t parent,
                                 const char *text, const axp_ui_handle_v1 *token) {
  (void)ctx;
  node *n = &g_nodes[id];
  memset(n, 0, sizeof *n);
  n->kind = kind;
  n->parent = parent;
  n->live = 1;
  if (kind == AXP_NODE_TEXT || kind == AXP_NODE_BUTTON) {
    wchar_t wide[AXP_UI_MAX_TEXT_BYTES + 1u];
    if (!to_wide(text, wide, (int)(AXP_UI_MAX_TEXT_BYTES + 1u))) return AXP_UI_BAD_ARGUMENT;
    const DWORD style = WS_CHILD | WS_VISIBLE | (kind == AXP_NODE_BUTTON ? BS_PUSHBUTTON : SS_LEFT);
    n->hwnd = CreateWindowExW(0, kind == AXP_NODE_BUTTON ? L"BUTTON" : L"STATIC", wide, style, 0, 0, 10, 10,
                              g_window, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    if (!n->hwnd) return AXP_UI_UNSUPPORTED;
    SendMessageW(n->hwnd, WM_SETFONT, (WPARAM)g_font, TRUE);
    measure(n, wide);
    if (token) n->token = *token;
  }
  relayout();
  return AXP_UI_OK;
}

static axp_ui_result set_text(void *ctx, uint32_t id, const char *text) {
  (void)ctx;
  wchar_t wide[AXP_UI_MAX_TEXT_BYTES + 1u];
  if (!to_wide(text, wide, (int)(AXP_UI_MAX_TEXT_BYTES + 1u))) return AXP_UI_BAD_ARGUMENT;
  if (!SetWindowTextW(g_nodes[id].hwnd, wide)) return AXP_UI_UNSUPPORTED;
  measure(&g_nodes[id], wide);
  relayout();
  return AXP_UI_OK;
}

static axp_ui_result remove_node(void *ctx, uint32_t id) {
  (void)ctx;
  if (g_nodes[id].hwnd) DestroyWindow(g_nodes[id].hwnd);
  memset(&g_nodes[id], 0, sizeof g_nodes[id]);
  relayout();
  return AXP_UI_OK;
}

static void quarantined(void *ctx, axp_ui_result why) {
  (void)ctx;
  wchar_t message[64];
  swprintf(message, 64, L"This app stopped (error %d).", (int)why);
  CreateWindowExW(0, L"STATIC", message, WS_CHILD | WS_VISIBLE, MARGIN, MARGIN, 320, TEXT_HEIGHT, g_window, NULL,
                  GetModuleHandleW(NULL), NULL);
}

static int smoke_press(void *ctx, uint32_t id) {
  (void)ctx;
  if (id > AXP_UI_MAX_NODES || !g_nodes[id].live || g_nodes[id].kind != AXP_NODE_BUTTON) return 0;
  /* BM_CLICK takes the control's own path to WM_COMMAND. It can be dropped when
   * the parent is inactive, as on a CI desktop, so activate it first. */
  SetActiveWindow(g_window);
  SendMessageW(g_nodes[id].hwnd, BM_CLICK, 0, 0);
  return 1;
}

static int smoke_read(void *ctx, uint32_t id, char *out, size_t capacity) {
  (void)ctx;
  if (id > AXP_UI_MAX_NODES || !g_nodes[id].hwnd) return 0;
  wchar_t wide[AXP_UI_MAX_TEXT_BYTES + 1u];
  GetWindowTextW(g_nodes[id].hwnd, wide, (int)(AXP_UI_MAX_TEXT_BYTES + 1u));
  return WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, (int)capacity, NULL, NULL) > 0;
}

static int smoke_ready(void *ctx) {
  (void)ctx;
  return IsWindowVisible(g_window);
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
  switch (message) {
    case WM_AXP_DRAIN: {
      const uint64_t generation = (uint64_t)(uint32_t)wparam |
                                  ((uint64_t)(uint32_t)lparam << 32);
      const axp_drain_ticket ticket = {(uintptr_t)g_app, generation};
      /* No raw callback pointer is consumed. Old messages cannot wake a
       * new app at the same malloc address after scene retirement. */
      if (g_app && axp_drain_accepts(&g_epoch, ticket, (uintptr_t)g_app))
        axp_app_drain(g_app);
      return 0;
    }
    case WM_COMMAND: {
      const uint32_t id = (uint32_t)LOWORD(wparam);
      /* WM_COMMAND with a forged button id and NULL/alien HWND must not
       * exercise a valid scene capability. Require its real child control. */
      if (HIWORD(wparam) == BN_CLICKED && id >= 1 && id <= AXP_UI_MAX_NODES &&
          g_app && g_nodes[id].live && g_nodes[id].kind == AXP_NODE_BUTTON &&
          g_nodes[id].hwnd && (HWND)lparam == g_nodes[id].hwnd &&
          GetParent(g_nodes[id].hwnd) == g_window)
        axp_app_press(g_app, g_nodes[id].token);
      return 0;
    }
    case WM_TIMER: {
      static const axp_smoke_driver driver = {NULL, smoke_press, smoke_read, smoke_ready};
      const axp_smoke_status status = axp_smoke_tick(&g_smoke, g_app, &driver);
      if (status != AXP_SMOKE_RUNNING) {
        KillTimer(hwnd, SMOKE_TIMER);
        char line[512];
        axp_smoke_report(&g_smoke, g_app, "windows", line, sizeof line);
        puts(line);
        fflush(stdout);
        g_exit_code = status == AXP_SMOKE_PASS ? 0 : 1;
        DestroyWindow(hwnd);
      }
      return 0;
    }
    case WM_DESTROY:
      PostQuitMessage(g_exit_code);
      return 0;
    default:
      return DefWindowProcW(hwnd, message, wparam, lparam);
  }
}

int main(void) {
  g_ui_thread = GetCurrentThreadId();
  SetProcessDPIAware();
  HINSTANCE instance = GetModuleHandleW(NULL);
  WNDCLASSW cls = {0};
  cls.lpfnWndProc = window_proc;
  cls.hInstance = instance;
  cls.lpszClassName = L"AttoXPWindow";
  cls.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
  cls.hCursor = LoadCursor(NULL, IDC_ARROW);
  RegisterClassW(&cls);
  g_window = CreateWindowExW(0, cls.lpszClassName, L"AttoXP", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT,
                             CW_USEDEFAULT, 520, 360, NULL, NULL, instance, NULL);
  if (!g_window) return 1;
  NONCLIENTMETRICSW metrics;
  metrics.cbSize = sizeof metrics;
  SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof metrics, &metrics, 0);
  g_font = CreateFontIndirectW(&metrics.lfMessageFont);

  const axp_adapter_v1 adapter = {
      sizeof adapter, 0, NULL, is_ui, post_drain, create_node, set_text, remove_node, NULL, quarantined,
  };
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
  ShowWindow(g_window, SW_SHOWDEFAULT);
  UpdateWindow(g_window);
  const int smoke = getenv("AXP_SMOKE") != NULL;
  if (smoke && started == AXP_UI_OK) {
    /* Real native Win32 negative proof on both Counter and Navigation.
     * Previously this forged WM_COMMAND added an event without a click. */
    for (uint32_t id = 1; id <= AXP_UI_MAX_NODES; ++id) {
      if (!g_nodes[id].live || g_nodes[id].kind != AXP_NODE_BUTTON) continue;
      /* Each vector must leave the production scene event queue unchanged.
       * Real BM_CLICK remains exercised by the normal UI smoke driver. */
      const struct {
        WPARAM wparam;
        LPARAM lparam;
      } forgeries[] = {
        {MAKEWPARAM(id, BN_CLICKED), 0},
        {MAKEWPARAM(id, BN_CLICKED), (LPARAM)g_window},
        {MAKEWPARAM(0, BN_CLICKED), (LPARAM)g_nodes[id].hwnd},
        {MAKEWPARAM(id, BN_DOUBLECLICKED), (LPARAM)g_nodes[id].hwnd},
      };
      const uint32_t before = axp_app_pending_events(g_app);
      for (size_t n = 0; n < sizeof forgeries / sizeof forgeries[0]; ++n) {
        SendMessageW(g_window, WM_COMMAND, forgeries[n].wparam, forgeries[n].lparam);
        if (axp_app_pending_events(g_app) != before) {
          fprintf(stderr, "ATTOXP_WIN32_FORGED_BUTTON_COMMAND_ACCEPTED case=%u\n", (unsigned)n);
          return 93;
        }
        printf("ATTOXP_WIN32_FORGED_BUTTON_COMMAND_REJECTED case=%u\n", (unsigned)n);
      }
      /* A bogus WM_APP drain must not dereference the supplied pointer. */
      SendMessageW(g_window, WM_AXP_DRAIN, 0, (LPARAM)1);
      if (axp_app_pending_events(g_app) != before) return 94;
      puts("ATTOXP_WIN32_STALE_DRAIN_POINTER_REJECTED");
      break;
    }
  }
  if (started != AXP_UI_OK) {
    fprintf(stderr, "AXP_SMOKE FAIL start status=%d\n", started);
    if (smoke) return 1;
  } else if (smoke) {
    axp_smoke_begin(&g_smoke, axp_smoke_linked());
    SetTimer(g_window, SMOKE_TIMER, 20, NULL);
  }
  MSG msg;
  while (GetMessageW(&msg, NULL, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  if (g_app) {
    axp_app *retiring = g_app;
    g_app = NULL;
    axp_drain_retire(&g_epoch, (uintptr_t)retiring);
    axp_app_close(retiring);
    axp_app_destroy(retiring);
  }
  DeleteObject(g_font);
  return (int)msg.wParam;
}
