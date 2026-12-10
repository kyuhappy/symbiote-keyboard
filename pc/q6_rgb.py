"""Keychron Q6 RGB control over the stock VIA raw-HID protocol.

Uses only "noeeprom" setters on the keyboard side, so nothing is saved to the
keyboard: unplugging it restores whatever lighting was configured in VIA.
"""
import hid

VID, PID = 0x3434, 0x0161
USAGE_PAGE, USAGE = 0xFF60, 0x61
REPORT = 32

# VIA protocol command ids
GET_PROTOCOL_VERSION = 0x01
CUSTOM_SET = 0x07
CUSTOM_GET = 0x08
# VIA v12 channel / value ids for rgb_matrix
CH_RGB_MATRIX = 0x03
V_BRIGHTNESS, V_EFFECT, V_SPEED, V_COLOR = 1, 2, 3, 4
# Legacy (VIA v9 and older) lighting value ids
L_BRIGHTNESS, L_EFFECT, L_SPEED, L_COLOR = 0x80, 0x81, 0x82, 0x83

EFFECT_SOLID = 1  # RGB_MATRIX_SOLID_COLOR is always mode 1


def find_path():
    for d in hid.enumerate(VID, PID):
        if d["usage_page"] == USAGE_PAGE and d["usage"] == USAGE:
            return d["path"]
    return None


class Q6:
    def __init__(self):
        path = find_path()
        if not path:
            raise OSError("Keychron Q6 raw HID interface not found")
        self.dev = hid.device()
        self.dev.open_path(path)
        self.version = self._version()

    def close(self):
        try:
            self.dev.close()
        except Exception:
            pass

    def _xfer(self, *payload):
        """Send one VIA report and return its echo.

        Every open handle sees every reply (other tools such as VIA may share the
        keyboard), so skip replies that don't echo this request, and resend if
        the keyboard dropped it.
        """
        buf = bytes(payload) + bytes(REPORT - len(payload))
        head = bytes(payload[:3 if payload[0] in (CUSTOM_SET, CUSTOM_GET) else 1])
        # Drop replies to other programs that piled up since our last call;
        # otherwise our own reply can sit behind them and look "lost".
        for _ in range(64):
            if not self.dev.read(REPORT, 1):  # 1 ms; 0 would mean "wait forever"
                break
        for _ in range(3):
            self.dev.write(b"\x00" + buf)  # leading report id for Windows
            for _ in range(4):
                r = bytes(self.dev.read(REPORT, 300))
                if not r:
                    break
                if r[:len(head)] == head:
                    return r
        raise OSError("no reply from keyboard")

    def _version(self):
        r = self._xfer(GET_PROTOCOL_VERSION)
        return (r[1] << 8) | r[2]

    @property
    def legacy(self):
        return self.version < 0x000B

    def _get(self, vid, n):
        if self.legacy:
            r = self._xfer(CUSTOM_GET, {V_BRIGHTNESS: L_BRIGHTNESS, V_EFFECT: L_EFFECT,
                                         V_SPEED: L_SPEED, V_COLOR: L_COLOR}[vid])
            return list(r[2:2 + n])
        r = self._xfer(CUSTOM_GET, CH_RGB_MATRIX, vid)
        return list(r[3:3 + n])

    def _set(self, vid, *vals):
        if self.legacy:
            self._xfer(CUSTOM_SET, {V_BRIGHTNESS: L_BRIGHTNESS, V_EFFECT: L_EFFECT,
                                     V_SPEED: L_SPEED, V_COLOR: L_COLOR}[vid], *vals)
        else:
            self._xfer(CUSTOM_SET, CH_RGB_MATRIX, vid, *vals)

    def snapshot(self):
        return {
            "brightness": self._get(V_BRIGHTNESS, 1)[0],
            "effect": self._get(V_EFFECT, 1)[0],
            "speed": self._get(V_SPEED, 1)[0],
            "color": self._get(V_COLOR, 2),
        }

    def restore(self, snap):
        """Put back saved lighting. Verified by reading back, so a dropped command
        can't leave the board half-restored (e.g. old solid effect + your color)."""
        want = [snap["effect"], snap["speed"], list(snap["color"]), snap["brightness"]]
        for _ in range(3):
            self._set(V_EFFECT, snap["effect"])
            self._set(V_SPEED, snap["speed"])
            self._set(V_COLOR, *snap["color"])
            self._set(V_BRIGHTNESS, snap["brightness"])
            s = self.snapshot()
            if [s["effect"], s["speed"], s["color"], s["brightness"]] == want:
                return
        raise OSError("keyboard did not take the saved lighting")

    def effect(self, effect, hue, sat, speed, brightness):
        """Set effect number, color, speed and brightness (all 0-255). Verified by reading back."""
        for _ in range(3):
            self._set(V_EFFECT, effect)
            self._set(V_COLOR, hue, sat)
            self._set(V_SPEED, speed)
            self._set(V_BRIGHTNESS, brightness)
            if (self._get(V_EFFECT, 1)[0] == effect and self._get(V_COLOR, 2) == [hue, sat]
                    and self._get(V_SPEED, 1)[0] == speed):
                return
        raise OSError("keyboard did not take the effect")

    def solid(self, hue, sat, brightness):
        self.effect(EFFECT_SOLID, hue, sat, 128, brightness)

    def brightness(self, value):
        self._set(V_BRIGHTNESS, value)


if __name__ == "__main__":
    q = Q6()
    print("VIA protocol version:", hex(q.version), "(legacy)" if q.legacy else "")
    print("current lighting:", q.snapshot())
    q.close()
