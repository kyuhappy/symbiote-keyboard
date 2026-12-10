#!/bin/bash
# Flash firmware/bin/keychron_q6_ansi_encoder_symbiote.bin with dfu-util.
# Put the keyboard in its bootloader first: either unplug it, hold Esc and plug
# it back in, or (with this firmware already on it) run
#   py -I pc/enter_bootloader.py
# Flashing resets the lighting settings; run pc/set_default.py afterwards.
HERE="$(cd "$(dirname "$0")/.." && pwd)"
BIN="${1:-$HERE/firmware/bin/keychron_q6_ansi_encoder_symbiote.bin}"
DFU="${DFU:-dfu-util}"
echo "waiting for the bootloader (0483:df11)..."
for i in $(seq 1 300); do
  if "$DFU" -l 2>/dev/null | grep -q "0483:df11"; then
    "$DFU" -a 0 -d 0483:df11 -s 0x08000000:leave -D "$BIN"
    exit $?
  fi
  sleep 1
done
echo "timed out: no bootloader seen"
exit 1
