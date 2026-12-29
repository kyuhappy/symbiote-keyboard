"""Choose which effect is your everyday ("idle") lighting, i.e. switch profile.

usage: py -I set_default.py <effect> [brightness=255] [speed=128]
  29  white shimmer + orange rings on key presses
  31  orange | white diagonal split

Stops the status light, saves the effect to the keyboard once (it survives
unplugging), records it in baseline.json, and starts the status light again.
"""
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from q6_rgb import Q6  # noqa: E402

effect = int(sys.argv[1])
level = int(sys.argv[2]) if len(sys.argv) > 2 else 255
speed = int(sys.argv[3]) if len(sys.argv) > 3 else 128
if effect in (25, 26, 27, 28, 30, 33):
    sys.exit("25-28 and 30 are status effects; pick another one (e.g. 29 or 31).")

stop = os.path.join(HERE, "stop")
open(stop, "w").close()
for _ in range(20):  # wait for the status light to exit (it deletes the file)
    if not os.path.exists(stop):
        break
    time.sleep(0.5)
else:
    os.remove(stop)  # it wasn't running

q = Q6()
try:
    q.effect(effect, 0, 255, speed, level)
    q._xfer(0x09, 0x03)  # one save to the keyboard
    snap = q.snapshot()
finally:
    q.close()
with open(os.path.join(HERE, "baseline.json"), "w", encoding="utf-8") as f:
    json.dump(snap, f)
print("everyday lighting:", snap)
# start.cmd: pythonw.exe started through WMI, so the status light does not
# close together with whatever ran this script (e.g. a Claude app update)
subprocess.run(["cmd", "/c", os.path.join(HERE, "start.cmd")], cwd=HERE)
