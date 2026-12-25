#!/usr/bin/env python3
"""Static adapter source hardening checks; GUI execution is a separate workflow."""
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[1]
WIN=ROOT/"native/windows/attoxp_win32.c"
MAC=ROOT/"native/macos/attoxp_appkit.m"
LIN=ROOT/"native/linux/attoxp_gtk.c"

def check(win,mac,linux):
    required={
        "win-epoch":"axp_drain_accepts(&g_epoch, ticket, (uintptr_t)g_app)",
        "win-child-hwnd":"(HWND)lparam == g_nodes[id].hwnd",
        "win-child-parent":"GetParent(g_nodes[id].hwnd) == g_window",
        "win-real-negative":"ATTOXP_WIN32_FORGED_BUTTON_COMMAND_REJECTED",
        "win-wrong-control":"{MAKEWPARAM(id, BN_CLICKED), (LPARAM)g_window}",
        "win-wrong-id":"{MAKEWPARAM(0, BN_CLICKED), (LPARAM)g_nodes[id].hwnd}",
        "win-wrong-code":"{MAKEWPARAM(id, BN_DOUBLECLICKED), (LPARAM)g_nodes[id].hwnd}",
        "win-stale-message":"ATTOXP_WIN32_STALE_DRAIN_POINTER_REJECTED",
        "win-teardown":"axp_drain_retire(&g_epoch, (uintptr_t)retiring);",
        "mac-scheduled-pointer":"axp_drain_accepts(&g_epoch, ticket, (uintptr_t)g_app)",
        "mac-teardown":"axp_drain_retire(&g_epoch, (uintptr_t)retiring);",
        "linux-scheduled-pointer":"axp_drain_accepts(&g_epoch, *ticket, (uintptr_t)g_app)",
        "linux-teardown":"axp_drain_retire(&g_epoch, (uintptr_t)retiring);",
    }
    sources={"win":win,"mac":mac,"linux":linux}
    for name,pattern in required.items():
        if pattern not in sources[name.split("-")[0]]:
            raise ValueError("missing adapter lifetime fence: "+name)
    if "axp_app_drain((axp_app *)lparam);" in win or "(axp_app *)lparam == g_app" in win:
        raise ValueError("stale Win32 message pointer consumed")
    if "dispatch_async(dispatch_get_main_queue(), ^{ axp_app_drain(app); });" in mac or "g_app == app" in mac:
        raise ValueError("stale AppKit dispatch pointer consumed")
    if "g_app == (axp_app *)app" in linux:
        raise ValueError("GTK stale-pointer equality alone is ABA-unsafe")
    return True

class AdapterTests(unittest.TestCase):
    def test_real_source_guards(self):
        self.assertTrue(check(WIN.read_text(),MAC.read_text(),LIN.read_text()))

    def test_real_win32_forged_command_guard_mutation(self):
        w=WIN.read_text()
        original="(HWND)lparam == g_nodes[id].hwnd"
        self.assertEqual(w.count(original),1)
        with self.assertRaisesRegex(ValueError,"win-child-hwnd"):
            check(w.replace(original,"1"),MAC.read_text(),LIN.read_text())
        print("ATTOXP_WIN32_COMMAND_SOURCE_MUTANT_CAUGHT")

    def test_real_win32_parent_authority_guard_mutation(self):
        w=WIN.read_text()
        original="GetParent(g_nodes[id].hwnd) == g_window"
        self.assertEqual(w.count(original),1)
        with self.assertRaisesRegex(ValueError,"win-child-parent"):
            check(w.replace(original,"1"),MAC.read_text(),LIN.read_text())
        print("ATTOXP_WIN32_PARENT_SOURCE_MUTANT_CAUGHT")

    def test_real_macos_async_app_pointer_mutation(self):
        m=MAC.read_text()
        original="axp_drain_accepts(&g_epoch, ticket, (uintptr_t)g_app)"
        self.assertEqual(m.count(original),1)
        with self.assertRaisesRegex(ValueError,"mac-scheduled-pointer"):
            check(WIN.read_text(),m.replace(original,"1"),LIN.read_text())
        print("ATTOXP_APPKIT_ASYNC_POINTER_SOURCE_MUTANT_CAUGHT")

    def test_real_gtk_async_app_pointer_mutation(self):
        l=LIN.read_text()
        original="axp_drain_accepts(&g_epoch, *ticket, (uintptr_t)g_app)"
        self.assertEqual(l.count(original),1)
        with self.assertRaisesRegex(ValueError,"linux-scheduled-pointer"):
            check(WIN.read_text(),MAC.read_text(),l.replace(original,"1"))
        print("ATTOXP_GTK_IDLE_POINTER_SOURCE_MUTANT_CAUGHT")

if __name__=="__main__":
    unittest.main(verbosity=2)
