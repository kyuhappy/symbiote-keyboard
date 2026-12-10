"""Session keys above the numpad (the firmware sends F21-F24).

  F23 / F24 / F21 / F22 (keys 1-4) -> the Claude session lit on that key
                 (blue = working, orange blink = waiting for approval,
                 green = done). An unlit key does nothing. (Until 2026-12-09
                 keys 1-3 were Claude app, Downloads, Calculator and key 4
                 jumped to any waiting session.)

Runs as a background thread inside q6_status.py. F21-F24 don't exist on normal
keyboards, so nothing else uses them.

Privacy: to find a session in the Claude app, only the app's session index
files (local_*.json) are read, for their "cliSessionId" field - never the
conversation itself.
"""
import ctypes
import ctypes.wintypes as wt
import glob
import json
import os
import subprocess
import threading

VK_F21, VK_F22, VK_F23, VK_F24 = 0x84, 0x85, 0x86, 0x87
SLOT_KEYS = (VK_F23, VK_F24, VK_F21, VK_F22)  # keys 1-4 above the numpad
MOD_NOREPEAT = 0x4000
WM_HOTKEY = 0x0312

APP_SESSIONS = os.path.join(os.environ.get("LOCALAPPDATA", ""), "Claude-Data",
                            "claude_pzs8sxrjxfjjc", "claude-code-sessions")

ACTIONS = {}


def app_session_ids():
    """{Claude Code session id: Claude app session id (local_...)}"""
    found = {}
    for path in glob.glob(os.path.join(APP_SESSIONS, "*", "*", "local_*.json")):
        try:
            with open(path, encoding="utf-8") as f:
                cli = json.load(f).get("cliSessionId")
        except (OSError, ValueError, AttributeError):
            continue
        if cli:
            found[cli] = os.path.basename(path)[:-5]
    return found


class Jumper:
    """F22: open the next session that waits for approval."""

    def __init__(self, waiting, log):
        self.waiting = waiting  # () -> Claude Code session ids waiting, oldest first
        self.log = log
        self.last = None

    def __call__(self):
        ids = self.waiting()
        if not ids:
            return
        app = app_session_ids()
        targets = [app[s] for s in ids if s in app]
        if not targets:
            # waiting only in a terminal session, or the index lags: let the app choose
            os.startfile("claude://code/needs-input")
            return
        nxt = targets[(targets.index(self.last) + 1) % len(targets)] if self.last in targets else targets[0]
        self.last = nxt
        os.startfile(f"claude://code/needs-input?session={nxt}")


class SlotKey:
    """Keys 1-4: open the session whose status the key shows."""

    def __init__(self, n, slots, log, seen=None):
        self.n = n          # 0-3
        self.slots = slots  # () -> [Claude Code session id or None] per key
        self.log = log
        self.seen = seen    # (session id) -> mark a finished session as seen

    def __call__(self):
        sid = self.slots()[self.n]
        if not sid:
            return
        app = app_session_ids().get(sid)
        if not app:
            self.log(f"hotkey: key {self.n + 1} session not in the Claude app")
            return
        # /continue opens any (unarchived) session; /needs-input only finds
        # sessions waiting for input and shows the start page otherwise.
        os.startfile(f"claude://code/continue?session={app}")
        if self.seen:
            self.seen(sid)  # going there counts as having seen it


def _run(log, jump, slots, seen=None):
    user32 = ctypes.windll.user32
    actions = dict(ACTIONS)
    if jump:
        actions[VK_F22] = jump
    if slots:
        for n, vk in enumerate(SLOT_KEYS):
            actions[vk] = SlotKey(n, slots, log, seen)
    ids = {}
    for n, vk in enumerate(actions, start=1):
        if user32.RegisterHotKey(None, n, MOD_NOREPEAT, vk):
            ids[n] = vk
        else:
            log(f"hotkey: could not register vk {vk:#x} (in use?)")
    msg = wt.MSG()
    while user32.GetMessageW(ctypes.byref(msg), None, 0, 0) > 0:
        if msg.message == WM_HOTKEY and msg.wParam in ids:
            act = actions[ids[msg.wParam]]
            try:
                act() if callable(act) else subprocess.Popen(act)
            except Exception as e:  # never let one bad press end the hotkeys
                log(f"hotkey: launch failed {e!r}")


def start(log=lambda m: None, waiting=None, slots=None, seen=None):
    """waiting: () -> list of Claude Code session ids waiting for approval.
    slots: () -> session id shown on keys 1-4 (None for an unlit key)."""
    jump = Jumper(waiting, log) if waiting else None
    threading.Thread(target=_run, args=(log, jump, slots, seen), daemon=True, name="hotkeys").start()
