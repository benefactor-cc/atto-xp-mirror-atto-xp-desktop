# Native GUI adapter event authority and scheduled pointer lifetime

Audit uncovered two related concerns in native GUI adapters:

- The Win32 WM_COMMAND handler trusted a button node ID without checking
  the LPARAM HWND or its parent. A crafted command could enqueue the
  *existing valid button token* without originating from that native
  control. The handler now verifies the button kind, HWND identity, and
  parent window before accepting a click. The real Windows Counter and
  Navigation smoke path also sends a forged WM_COMMAND with a NULL HWND
  and refuses to continue if pending events increase.
- Asynchronous AppKit, GTK and Win32 drain dispatch previously stored
  raw runtime pointers. Retirement now clears the active app pointer
  before destruction and every queued drain checks the current
  application identity before dereferencing the posted pointer.

A separate exact-head host workflow enforces these source-local guards
with three deliberately weakened source mutants. The existing
native-smoke workflow compiles and runs actual Win32, AppKit, and GTK
widgets; only its stepful results can count as platform proof.

No other organization's private compiler source is mirrored. These
changes do not themselves prove official compiler-produced .atto guest
execution, OS sandboxing, or external hostile-process resistance.


### Expanded Windows native negative matrix

In both Counter and Navigation smoke, Win32 now sends four invalid
WM_COMMAND events: NULL HWND, parent HWND instead of the button HWND,
an out-of-range node ID with a real button HWND, and a non-BN_CLICKED
notification with the correct button. All four must leave the event
queue unchanged. It also injects a bogus WM_APP drain pointer and
requires no queued event change or crash. The ordinary BM_CLICK path
continues to prove that legitimate clicks work. A source mutation
removing the parent-window guard must be caught independently.
