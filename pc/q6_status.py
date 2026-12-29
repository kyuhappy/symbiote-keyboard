"""Show Claude Code session state on the Keychron Q6 backlight.

Reads (never writes) the per-session state files that the existing Claude Code
status hook keeps in ~/.claude/stream-deck-status/, and colors the keyboard:

    working  -> 33 blue voice waveform, as if the AI were talking
    waiting  -> 25 deep-orange rings from the center  (permission / question needs you)
    done     -> 27 green wave flowing left -> right    (until you have seen it - see SeenWatcher -,
                a new prompt, or DONE_HOLD seconds)
    notice   -> ripple from the top-right (Slack white, KakaoTalk yellow), drawn by the keyboard *over* any
                of the effects above for 3 s after a Slack/KakaoTalk notification
    limit    -> 30 red wine glass, filled to the real usage %  (usage >= LIMIT_PCT;
                                                        overrides all but waiting)
    idle     -> your own lighting (normally 29: white shimmer + orange rings on key presses)
Effects 25-33 exist only in the custom "ripple" firmware (keychron-q6-firmware/).

Run:  pyw q6_status.py   (background)   or   py q6_status.py   (console, Ctrl+C to stop)
Stop: create an empty file named "stop" next to this script (stop.cmd does it).
Stopping restores your lighting; so does unplugging the keyboard. If the process is
killed outright, the next start restores your lighting from baseline.json.
"""
import json
import os
import signal
import socket
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from q6_rgb import Q6, V_SPEED  # noqa: E402
from notices import NoticeWatcher  # noqa: E402
from overlays import Overlays  # noqa: E402
import hotkeys  # noqa: E402

STATUS_DIR = os.path.join(os.path.expanduser("~"), ".claude", "stream-deck-status")
POLL = 0.25          # seconds between state checks
BLINK = 0.5          # seconds per blink phase for "waiting"
DONE_HOLD = 7200     # seconds "done" stays green at most if you never look (2 h)
LOCK_PORT = 47901    # single-instance guard
HERE = os.path.dirname(os.path.abspath(__file__))
BASELINE = os.path.join(HERE, "baseline.json")  # your own lighting, saved on connect
STOP_FILE = os.path.join(HERE, "stop")          # create this file to stop cleanly

STATUS_BRIGHTNESS = 255  # 0-255 for status colors; None = use your own VIA brightness

# Per state: (effect number, hue, sat, speed), all 0-255. The custom effects keep
# their own colors in firmware, so hue/sat here are only labels.
# For "limit" the speed is replaced by the usage level (the wine height).
STATES = {
    "working": (33, 170, 255, 128),  # talking voice wave (until 2026-12-29: 26 blue rain)
    "waiting": (25, 4, 255, 128),    # orange rings
    "done":    (27, 85, 255, 128),   # green wave
    "notice":  (28, 0, 0, 160),      # white ripple
    "limit":   (30, 0, 255, 204),    # red wine; speed = level
}
NOTICE_HOLD = 3  # seconds the notification ripple shows
BLINK_STATES = set()  # states to blink by switching brightness, e.g. {"waiting"}

# Usage limit: red stays on while any of these limits is at/over LIMIT_PCT.
# Only "waiting" (orange) shows over it, since that one needs you.
# Read from the Agent Vitals Stream Deck plugin's cache; this script never calls the API.
LIMIT_PCT = int(os.environ.get("Q6_LIMIT_PCT", 80))  # env override is for testing
LIMIT_KEYS = ("fiveHour",)  # 5-hour limit only; weekly alert turned off 2026-12-14 (user request)
USAGE_CACHE = os.path.join(os.environ.get("APPDATA", ""), "Elgato", "StreamDeck", "Plugins",
                           "dev.tapparello.agent-vitals.sdPlugin", "usage-cache.json")


LOG = os.path.join(HERE, "q6_status.log")


def log(msg):
    try:
        if os.path.exists(LOG) and os.path.getsize(LOG) > 128 * 1024:
            os.replace(LOG, LOG + ".1")
        with open(LOG, "a", encoding="utf-8") as f:
            f.write(time.strftime("%H:%M:%S ") + msg + "\n")
    except OSError:
        pass


def usage_over_limit():
    """Highest LIMIT_KEYS usage % that is at/over LIMIT_PCT in a window that hasn't
    reset yet, or None."""
    try:
        with open(USAGE_CACHE, encoding="utf-8") as f:
            usage = json.load(f).get("usage") or {}
    except (OSError, ValueError):
        return None
    now = time.time()
    worst = None
    for key in LIMIT_KEYS:
        u = usage.get(key) or {}
        pct = u.get("pct")
        if not isinstance(pct, (int, float)) or pct < LIMIT_PCT:
            continue
        resets = u.get("resetsAt")
        if resets:
            try:
                from datetime import datetime
                if datetime.fromisoformat(resets).timestamp() <= now:
                    continue  # window already reset; the cache is just old
            except ValueError:
                pass
        worst = pct if worst is None else max(worst, pct)
    return worst


def wine_level(pct):
    """Usage % -> wine height (effect speed 0-255)."""
    return max(0, min(255, round(pct * 255 / 100)))


def session_states():
    """{session id: (last update ms, state)} for sessions seen in the last 24 h."""
    try:
        names = [n for n in os.listdir(STATUS_DIR) if n.endswith(".json")]
    except OSError:
        return {}
    now = time.time() * 1000
    sessions = {}
    for n in names:
        try:
            with open(os.path.join(STATUS_DIR, n), encoding="utf-8") as f:
                s = json.load(f)
        except (OSError, ValueError):
            continue
        at = s.get("at") or 0
        age = now - at
        if age > 24 * 3600e3:
            continue
        st = s.get("state")
        if st == "done" and (s.get("seen") or age > DONE_HOLD * 1000):
            st = "idle"
        if st == "working" and age > 2 * 3600e3:
            st = "idle"
        sessions[n[:-5]] = (at, st)
    return sessions


def unseen_done():
    """{session id: (at, "done")} for finished sessions not yet seen."""
    out = {}
    try:
        names = [n for n in os.listdir(STATUS_DIR) if n.endswith(".json")]
    except OSError:
        return out
    now = time.time() * 1000
    for n in names:
        try:
            with open(os.path.join(STATUS_DIR, n), encoding="utf-8") as f:
                s = json.load(f)
        except (OSError, ValueError):
            continue
        at = s.get("at") or 0
        if s.get("state") == "done" and not s.get("seen") and now - at < DONE_HOLD * 1000:
            out[n[:-5]] = (at, "done")
    return out


def summary(sessions=None):
    """Same rule as the Stream Deck key: a waiting session wins, else the latest one."""
    sessions = list((session_states() if sessions is None else sessions).values())
    waiting = [x for x in sessions if x[1] == "waiting"]
    pick = max(waiting or sessions, default=None)
    return pick[1] if pick else "idle"


def waiting_ids():
    """Session ids waiting for approval, oldest first (key 4 jumps to them)."""
    s = session_states()
    return [sid for sid, (at, st) in sorted(s.items(), key=lambda x: x[1][0]) if st == "waiting"]


def mark_seen(sid):
    """Mark a finished session as seen, in the same file and the same way as
    the Stream Deck plugin does, so its key clears too. Only the "seen" field
    is changed, and only while the session is still "done"."""
    path = os.path.join(STATUS_DIR, sid + ".json")
    try:
        with open(path, encoding="utf-8") as f:
            s = json.load(f)
        if s.get("state") != "done" or s.get("seen"):
            return False
        s["seen"] = True
        tmp = f"{path}.{os.getpid()}.tmp"
        with open(tmp, "w", encoding="utf-8") as f:
            json.dump(s, f)
        os.replace(tmp, path)
        return True
    except (OSError, ValueError):
        return False


class SeenWatcher:
    """You count as having seen a finished session when you actually use the
    Claude app after it finished: the Claude window is in front *and* there was
    keyboard or mouse input just now. A window left open while you are away, or
    typing in another app (KakaoTalk, ...), does not count.
    Only the foreground window's program name and the time of the last input
    are read - never what was typed."""
    GRACE_MS = 1500   # input right after it finished doesn't count (let the green show)
    FRESH_MS = 700    # "just now": input within this many ms (a bit over POLL)

    def __init__(self):
        import ctypes
        import ctypes.wintypes as wt
        self.ct, self.wt = ctypes, wt
        self.user32, self.kernel32 = ctypes.windll.user32, ctypes.windll.kernel32

        class LASTINPUTINFO(ctypes.Structure):
            _fields_ = [("cbSize", wt.UINT), ("dwTime", wt.DWORD)]
        self.lii = LASTINPUTINFO()
        self.lii.cbSize = ctypes.sizeof(LASTINPUTINFO)

    def _input_age_ms(self):
        if not self.user32.GetLastInputInfo(self.ct.byref(self.lii)):
            return None
        return (self.kernel32.GetTickCount() - self.lii.dwTime) & 0xFFFFFFFF

    def _claude_in_front(self):
        hwnd = self.user32.GetForegroundWindow()
        if not hwnd:
            return False
        pid = self.wt.DWORD()
        self.user32.GetWindowThreadProcessId(hwnd, self.ct.byref(pid))
        h = self.kernel32.OpenProcess(0x1000, False, pid.value)  # QUERY_LIMITED_INFORMATION
        if not h:
            return False
        try:
            buf = self.ct.create_unicode_buffer(260)
            size = self.wt.DWORD(260)
            if not self.kernel32.QueryFullProcessImageNameW(h, 0, buf, self.ct.byref(size)):
                return False
            return os.path.basename(buf.value).lower() == "claude.exe"
        finally:
            self.kernel32.CloseHandle(h)

    def check(self, raw):
        """raw: {session id: (at ms, state)} as in the files (before DONE_HOLD)."""
        done = [(sid, at) for sid, (at, st) in raw.items() if st == "done"]
        if not done:
            return
        age = self._input_age_ms()
        if age is None or age > self.FRESH_MS or not self._claude_in_front():
            return
        input_at = time.time() * 1000 - age
        for sid, at in done:
            if input_at >= at + self.GRACE_MS and mark_seen(sid):
                log(f"seen: {sid[:8]} (Claude app in use)")


class Runner:
    def __init__(self):
        self.q = None
        self.snap = None      # your lighting, captured on connect
        self.shown = "idle"   # state currently on the keyboard
        self.blink_on = True
        self.blink_at = 0.0
        self.speed = None
        self.notice_sent = None
        self.notices = NoticeWatcher(log=log)
        self.overlays = Overlays(log)
        self.seen = SeenWatcher()

    def connect(self):
        try:
            self.q = Q6()
            snap = self.q.snapshot()
            r = self.q._xfer(0x02, 0x01)  # keyboard uptime, to tell a reset/replug from a stall
            log(f"keyboard uptime {int.from_bytes(bytes(r[2:6]), 'big') / 1000:.0f} s")
        except Exception:
            self.q = None
            return
        # Any effect the status light uses counts as ours, whatever the color: a
        # half-finished restore can leave our effect with your color, and that must
        # never be saved as your lighting. (So don't pick 25-28 or 30 for your own;
        # 29, the idle effect, is meant to be yours.)
        ours = snap["effect"] in {v[0] for v in STATES.values()}
        if ours:
            # Left over from an interrupted run: use the saved lighting.
            try:
                with open(BASELINE, encoding="utf-8") as f:
                    snap = json.load(f)
            except (OSError, ValueError):
                pass
            log(f"connect: keyboard showed status effect {snap.get('effect')}, kept saved lighting")
        else:
            try:
                with open(BASELINE, "w", encoding="utf-8") as f:
                    json.dump(snap, f)
            except OSError:
                pass
            log(f"connect: saved your lighting {snap}")
        self.snap = snap
        self.shown = "override" if ours else "idle"  # forces a restore if now idle
        self.overlays.reset()  # keyboard RAM is empty after (re)connect

    def restore(self):
        if self.q and self.snap and self.shown != "idle":
            try:
                self.q.restore(self.snap)
            except Exception as e:
                log(f"restore failed: {e!r}")
                raise  # loop drops the device and retries on reconnect
        self.shown = "idle"

    def show(self, state, speed=None):
        if state == "idle":
            self.restore()
            return
        now = time.monotonic()
        level = self.snap["brightness"] if STATUS_BRIGHTNESS is None else STATUS_BRIGHTNESS
        speed = STATES[state][3] if speed is None else speed
        if state != self.shown:
            self.q.effect(*STATES[state][:3], speed, level)
            self.shown = state
            self.speed = speed
            self.blink_on, self.blink_at = True, now
        elif speed != self.speed:
            self.q._set(V_SPEED, speed)  # e.g. the wine level moved
            self.speed = speed
        elif state in BLINK_STATES and now - self.blink_at >= BLINK:
            self.blink_on = not self.blink_on
            self.blink_at = now
            self.q.brightness(level if self.blink_on else 0)

    def loop(self):
        while True:
            if os.path.exists(STOP_FILE):
                try:
                    os.remove(STOP_FILE)
                except OSError:
                    pass
                return
            if not self.q:
                self.connect()
                if not self.q:
                    time.sleep(2)
                    continue
            try:
                sessions = session_states()
                if any(st == "done" for _, st in sessions.values()):
                    try:
                        self.seen.check(unseen_done())
                    except Exception as e:
                        log(f"seen check failed: {e!r}")
                    sessions = session_states()
                state, speed = summary(sessions), None
                self.overlays.update(self.q, {sid: st for sid, (_, st) in sessions.items()},
                                     state, USAGE_CACHE)
                if state != "waiting":
                    pct = usage_over_limit()
                    if pct is not None:
                        state, speed = "limit", wine_level(pct)
                # Notifications are drawn by the keyboard over whatever is showing.
                if self.notices.active(NOTICE_HOLD) and self.notices.last_at != self.notice_sent:
                    self.notice_sent = self.notices.last_at
                    self.q._xfer(0x07, 0x00, 0xB1, self.notices.last_kind)  # 3 s ripple: Slack white, Kakao yellow
                if state != self.shown:
                    log(f"{self.shown} -> {state}" + (f" ({speed})" if speed is not None else ""))
                self.show(state, speed)
            except Exception as e:
                log(f"error: {e!r}")
                # Keyboard unplugged or busy: drop it and reconnect.
                try:
                    self.q.close()
                except Exception:
                    pass
                self.q = None
            time.sleep(POLL)


def main():
    lock = socket.socket()
    try:
        lock.bind(("127.0.0.1", LOCK_PORT))
    except OSError:
        print("q6_status is already running.")
        return
    r = Runner()

    def safe_restore():
        try:
            r.restore()
        except Exception:
            pass  # already logged; next start restores from baseline.json

    def stop(*_):
        safe_restore()
        if r.q:
            r.q.close()
        sys.exit(0)

    signal.signal(signal.SIGINT, stop)
    signal.signal(signal.SIGTERM, stop)
    if hasattr(signal, "SIGBREAK"):
        signal.signal(signal.SIGBREAK, stop)
    log("start")
    # keys 1-4 above the numpad (F23/F24/F21/F22) open the session lit on them
    hotkeys.start(log, slots=lambda: list(r.overlays.slots), seen=mark_seen)
    try:
        r.loop()
    finally:
        safe_restore()
        log("stop")


if __name__ == "__main__":
    main()
