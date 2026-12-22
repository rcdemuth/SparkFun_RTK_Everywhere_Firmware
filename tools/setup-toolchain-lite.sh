#!/usr/bin/env bash
# Install the toolchain RTK Lite needs. Safe to re-run (idempotent).
#   - arduino-cli (reuses ~/.local/bin/arduino-cli when present)
#   - cores: esp32:esp32@3.0.7 (shared with RTK Everywhere), rp2040:rp2040@6.5.0 (earlephilhower
#     arduino-pico), adafruit:nrf52@1.7.0
#   - adafruit-nrfutil (pip) for the nRF52 DFU .zip
#   - the pinned libraries from research/proto2/LIBRARIES.md, installed into a SEPARATE sketchbook
#     (~/Arduino-lite) so they never change how RTK Everywhere resolves its own libraries.
# The arduino-cli config used for RTK Lite is written to $LITE_CONFIG (default ~/.arduino-lite/arduino-cli.yaml).
# It shares directories.data (~/.arduino15) with RTK Everywhere so the esp32 3.0.7 core is installed once.
set -euo pipefail
ESP32_CORE="${ESP32_CORE:-3.0.7}"
PICO_CORE="${PICO_CORE:-6.5.0}"
NRF52_CORE="${NRF52_CORE:-1.7.0}"
BIN_DIR="${BIN_DIR:-$HOME/.local/bin}"
LITE_CONFIG="${LITE_CONFIG:-$HOME/.arduino-lite/arduino-cli.yaml}"
LITE_SKETCHBOOK="${LITE_SKETCHBOOK:-$HOME/Arduino-lite}"
mkdir -p "$BIN_DIR" "$(dirname "$LITE_CONFIG")" "$LITE_SKETCHBOOK/libraries"
export PATH="$BIN_DIR:$HOME/.local/bin:$PATH"

if ! command -v arduino-cli >/dev/null; then
  curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | BINDIR="$BIN_DIR" sh
fi

DATA_DIR="$(arduino-cli config get directories.data 2>/dev/null || echo "$HOME/.arduino15")"
[ -n "$DATA_DIR" ] || DATA_DIR="$HOME/.arduino15"
cat > "$LITE_CONFIG" <<YAML
board_manager:
  additional_urls:
    - https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
    - https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
    - https://adafruit.github.io/arduino-board-index/package_adafruit_index.json
directories:
  data: $DATA_DIR
  user: $LITE_SKETCHBOOK
library:
  enable_unsafe_install: true
YAML
CLI=(arduino-cli --config-file "$LITE_CONFIG")

"${CLI[@]}" core update-index
"${CLI[@]}" lib update-index >/dev/null

have_core() { "${CLI[@]}" core list | grep -Eq "^$1 +$2 "; }
have_core esp32:esp32 "$ESP32_CORE" || "${CLI[@]}" core install "esp32:esp32@$ESP32_CORE"
have_core rp2040:rp2040 "$PICO_CORE" || "${CLI[@]}" core install "rp2040:rp2040@$PICO_CORE"
have_core adafruit:nrf52 "$NRF52_CORE" || "${CLI[@]}" core install "adafruit:nrf52@$NRF52_CORE"

# nRF52: the core's last build step packages a DFU .zip with adafruit-nrfutil
if ! command -v adafruit-nrfutil >/dev/null; then
  pip install --quiet --user adafruit-nrfutil 2>/dev/null ||
    pip install --quiet --user --break-system-packages adafruit-nrfutil 2>/dev/null ||
    pipx install adafruit-nrfutil 2>/dev/null || echo "WARNING: could not install adafruit-nrfutil (nRF52 .zip packaging)"
fi

# Pinned libraries (research/proto2/LIBRARIES.md, all compile-tested on the three cores)
LIBS=(
  "U8g2@2.36.19"
  "GxEPD2@1.6.9"
  "Adafruit GFX Library@2.0.1"
  "Adafruit BusIO@1.17.4"
  "GFX Library for Arduino@1.5.0"
  "hd44780@1.3.2"
  "RadioLib@7.8.1"
  "Adafruit NeoPixel@1.16.0"
)
installed="$("${CLI[@]}" lib list 2>/dev/null || true)"
for l in "${LIBS[@]}"; do
  name="${l%@*}"; ver="${l#*@}"
  if echo "$installed" | grep -Eq "^${name} +${ver} "; then continue; fi
  "${CLI[@]}" lib install --no-deps "$l"
done
echo "RTK Lite toolchain ready (config $LITE_CONFIG, libraries $LITE_SKETCHBOOK/libraries)"
"${CLI[@]}" core list
