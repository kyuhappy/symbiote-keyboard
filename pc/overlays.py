"""Extra keyboard overlays driven from the PC (custom "ripple" firmware, 07 00 B2..B7).

  B2  session keys   keys 1-4 above the numpad, one per Claude session
                     (blue breathing = working, orange blink = waiting for
                     approval, green = done); pressing a key opens its session
                     (see hotkeys.py)
  B3  English mode   (off: kept dark) right Alt glowed while typing English
  B4  usage gauge    (off: kept hidden) F1..F12 showed the 5-hour usage %
  B5  error flash    one red flash when a tool call or reply fails (hook_error.py)
  B6  fireworks      when Claude finishes (working -> done)
  B7  night mode     darker, warmer lighting between NIGHT_FROM and NIGHT_TO

The keyboard keeps these only in RAM, so everything is re-sent on connect
(and every RESEND seconds if that is set). Privacy: only the input *mode* (Hangul or not) of the
focused window is read, never what is typed.
"""
import ctypes
import ctypes.wintypes as wt
import json
import os
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ERROR_FILE = os.path.join(HERE, "last_error")   # touched by hook_error.py
NIGHT_FROM, NIGHT_TO = 23, 7                     # hours, local time
# Periodic re-send of unchanged values, in seconds (None = only on change and
# after a reconnect). Off since 2026-12-07: the laptop's USB controller reset
# itself repeatedly while this traffic ran, and not once in 40 min without it.
RESEND = None
SLOT_STATE = {"working": 1, "waiting": 4, "done": 3}  # 4 = hard orange blink


def korean_mode():
    """True if the focused window's input method is in Hangul mode, False if not,
    None if it can't be told (then the key stays dark)."""
    try:
        user32, imm32 = ctypes.windll.user32, ctypes.windll.imm32
        hwnd = user32.GetForegroundWindow()
        if not hwnd:
            return None
        ime = imm32.ImmGetDefaultIMEWnd(hwnd)
        if not ime:
            return None
        res = wt.DWORD()
        # WM_IME_CONTROL, IMC_GETCONVERSIONMODE; bit 0 = IME_CMODE_NATIVE (Hangul)
        ok = user32.SendMessageTimeoutW(ime, 0x283, 0x001, 0, 0x0002, 100, ctypes.byref(res))
        if not ok:
            return None
        return bool(res.value & 1)
    except Exception:
        return None


def is_night(now=None):
    h = time.localtime(now).tm_hour
    return h >= NIGHT_FROM or h < NIGHT_TO


def five_hour_pct(usage_cache):
    try:
        with open(usage_cache, encoding="utf-8") as f:
            u = (json.load(f).get("usage") or {}).get("fiveHour") or {}
    except (OSError, ValueError):
        return None
    pct = u.get("pct")
    if not isinstance(pct, (int, float)):
        return None
    resets = u.get("resetsAt")
    if resets:
        try:
            from datetime import datetime
            if datetime.fromisoformat(resets).timestamp() <= time.time():
                return 0  # window already reset
        except ValueError:
            pass
    return max(0, min(100, round(pct)))


class Overlays:
    def __init__(self, log):
        self.log = log
        self.slots = [None] * 4          # session id per key 1-4 above the numpad
        self.sent = {}                   # command -> last payload sent
        self.sent_at = 0.0
        self.error_seen = self._error_mtime()
        self.last_summary = None

    def reset(self):
        """Keyboard (re)connected: its RAM is empty, send everything again."""
        self.sent = {}

    @staticmethod
    def _error_mtime():
        try:
            return os.path.getmtime(ERROR_FILE)
        except OSError:
            return 0.0

    def _send(self, q, cmd, *payload, once=False):
        if not once and self.sent.get(cmd) == payload:
            return
        q._xfer(0x07, 0x00, cmd, *payload)
        if not once:
            self.sent[cmd] = payload

    def _slot_states(self, sessions):
        """sessions: {session_id: state}. Keep each session on the same key."""
        live = {sid: st for sid, st in sessions.items() if st in SLOT_STATE}
        self.slots = [sid if sid in live else None for sid in self.slots]
        for sid in sorted(live, key=lambda s: sessions_order(s, live)):
            if sid not in self.slots and None in self.slots:
                self.slots[self.slots.index(None)] = sid
        return tuple(SLOT_STATE[live[sid]] if sid else 0 for sid in self.slots)

    def update(self, q, sessions, summary_state, usage_cache):
        now = time.monotonic()
        if RESEND and now - self.sent_at >= RESEND:
            self.sent = {}                 # periodic refresh
            self.sent_at = now
        self._send(q, 0xB2, *self._slot_states(sessions))
        # Korean/English key and usage gauge: turned off 2026-12-07 (the Stream
        # Deck shows both). Sent once per connect only so they stay dark; the
        # keyboard drops them on its own after a replug.
        self._send(q, 0xB3, 0)
        self._send(q, 0xB4, 255)
        self._send(q, 0xB7, 1 if is_night() else 0)

        m = self._error_mtime()
        if m > self.error_seen:
            self.error_seen = m
            self.log("error flash")
            self._send(q, 0xB5, once=True)

        if summary_state == "done" and self.last_summary in ("working", "waiting"):
            self.log("fireworks")
            self._send(q, 0xB6, once=True)
        self.last_summary = summary_state


def sessions_order(sid, live):
    return sid  # stable order for new sessions (ids are random, so this is arbitrary but fixed)
