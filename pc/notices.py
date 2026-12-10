"""Notice when Slack or KakaoTalk shows a new notification.

Privacy: only *that* a notification arrived and from which app is looked at.
Message text, sender names and window titles are never read.

  Slack     - Windows toast notifications. Reads only the numeric id of the
              newest Slack row in the Windows notification database (read-only).
  KakaoTalk - its own popup windows (not Windows toasts). A new, visible, small
              KakaoTalk window (class EVA_Window_Dblclk, about 390x100) counts
              as a notification popup. Only window class and size are read.
"""
import ctypes
import ctypes.wintypes as wt
import os
import sqlite3
import time

WPN_DB = os.path.join(os.environ.get("LOCALAPPDATA", ""), "Microsoft", "Windows",
                      "Notifications", "wpndatabase.db")
SLACK_HANDLER = "%Slack%"           # e.g. 91750D7E.Slack_8she8kybcnzg4!Slack
KAKAO_EXE = "kakaotalk.exe"
KAKAO_POPUP_CLASS = "EVA_Window_Dblclk"
KAKAO_POPUP_W = (300, 480)          # popup size range (pixels)
KAKAO_POPUP_H = (60, 160)
POLL = 0.5                          # seconds between checks


class NoticeWatcher:
    def __init__(self, log=None):
        self.log = log or (lambda msg: None)
        self.last_at = 0.0          # monotonic time of the latest new notification
        self.last_kind = 0          # 0 Slack, 1 KakaoTalk (keyboard: white / yellow)
        self.checked_at = 0.0
        self.slack_id = None        # newest Slack notification id seen
        self.kakao_popups = None    # popup window handles currently shown

    def active(self, hold):
        """True for `hold` seconds after a new notification."""
        now = time.monotonic()
        if now - self.checked_at >= POLL:
            self.checked_at = now
            slack, kakao = self._slack_new(), self._kakao_new()
            if slack or kakao:
                self.last_at = now
                self.last_kind = 1 if kakao else 0
        return now - self.last_at < hold

    # ---- Slack --------------------------------------------------------------
    def _slack_new(self):
        try:
            uri = "file:" + WPN_DB.replace(os.sep, "/") + "?mode=ro"
            with sqlite3.connect(uri, uri=True, timeout=0.2) as db:
                row = db.execute(
                    "select max(n.Id) from Notification n join NotificationHandler h "
                    "on n.HandlerId = h.RecordId where h.PrimaryId like ? and n.Type = 'toast'",
                    (SLACK_HANDLER,)).fetchone()
        except sqlite3.Error:
            return False
        newest = row[0] if row and row[0] is not None else 0
        first = self.slack_id is None
        new = not first and newest > self.slack_id
        if first or newest > self.slack_id:
            self.slack_id = newest
        if new:
            self.log("notice: Slack")
        return new

    # ---- KakaoTalk ----------------------------------------------------------
    def _kakao_new(self):
        popups = _kakao_popup_windows()
        first = self.kakao_popups is None
        new = not first and bool(popups - self.kakao_popups)
        self.kakao_popups = popups
        if new:
            self.log("notice: KakaoTalk")
        return new


_user32 = ctypes.windll.user32
_kernel32 = ctypes.windll.kernel32
_PROCESS_QUERY_LIMITED_INFORMATION = 0x1000
_ENUM = ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)


def _exe_name(pid):
    h = _kernel32.OpenProcess(_PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
    if not h:
        return ""
    try:
        buf = ctypes.create_unicode_buffer(260)
        size = wt.DWORD(260)
        if _kernel32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(size)):
            return os.path.basename(buf.value).lower()
        return ""
    finally:
        _kernel32.CloseHandle(h)


def _kakao_popup_windows():
    found = set()
    names = {}

    def cb(hwnd, _):
        if not _user32.IsWindowVisible(hwnd):
            return True
        cls = ctypes.create_unicode_buffer(64)
        _user32.GetClassNameW(hwnd, cls, 64)
        if cls.value != KAKAO_POPUP_CLASS:
            return True
        r = wt.RECT()
        _user32.GetWindowRect(hwnd, ctypes.byref(r))
        w, h = r.right - r.left, r.bottom - r.top
        if not (KAKAO_POPUP_W[0] <= w <= KAKAO_POPUP_W[1] and KAKAO_POPUP_H[0] <= h <= KAKAO_POPUP_H[1]):
            return True
        pid = wt.DWORD()
        _user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        if pid.value not in names:
            names[pid.value] = _exe_name(pid.value)
        if names[pid.value] == KAKAO_EXE:
            found.add(hwnd)
        return True

    _user32.EnumWindows(_ENUM(cb), 0)
    return found


if __name__ == "__main__":
    # Watch and print, to test with a real message. Ctrl+C to stop.
    w = NoticeWatcher(log=print)
    print("watching Slack / KakaoTalk notifications...")
    print("KakaoTalk popups now:", len(_kakao_popup_windows()))
    while True:
        if w.active(0.6):
            pass
        time.sleep(0.25)
