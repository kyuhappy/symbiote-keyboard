"""Claude Code hook (PostToolUseFailure, StopFailure): mark that something failed,
so the status light flashes the keyboard red once. Reads nothing from the event."""
import os

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "last_error")
with open(path, "w", encoding="utf-8") as f:
    f.write("1")
