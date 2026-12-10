#!/bin/bash
# Build the symbiote firmware inside a Keychron qmk_firmware checkout.
#   QMK_HOME=/path/to/keychron/qmk_firmware  (branch 2025q3)  bash scripts/build.sh
# On Windows run it from the QMK MSYS shell.
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
: "${QMK_HOME:?set QMK_HOME to your Keychron qmk_firmware checkout}"
KM="$QMK_HOME/keyboards/keychron/q6/ansi_encoder/keymaps/symbiote"
mkdir -p "$KM"
cp "$HERE"/firmware/keymap/* "$KM/"
cd "$QMK_HOME"
qmk compile -kb keychron/q6/ansi_encoder -km symbiote
cp keychron_q6_ansi_encoder_symbiote.bin "$HERE/firmware/bin/"
echo "built: firmware/bin/keychron_q6_ansi_encoder_symbiote.bin"
