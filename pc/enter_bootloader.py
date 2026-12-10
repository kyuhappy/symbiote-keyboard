"""Ask the Q6 (custom 'ripple' firmware) to jump to its DFU bootloader, so new
firmware can be flashed without unplugging and holding Esc.
Sends VIA custom value 07 00 B0 'B' 'O' 'O' 'T'. Stock firmware ignores it.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from q6_rgb import Q6  # noqa: E402

q = Q6()
try:
    r = q._xfer(0x07, 0x00, 0xB0, *b"BOOT")
    print("accepted" if r[0] == 0x07 else f"refused (reply {r[:4].hex()})")
finally:
    q.close()
