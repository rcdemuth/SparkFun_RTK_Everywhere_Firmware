#!/usr/bin/env bash
# Build RTK Lite (Firmware/RTK_Lite) with arduino-cli.
#   tools/build_lite.sh <target> ...   build named targets (tools/targets_lite.txt)
#   tools/build_lite.sh all            build every target
#   tools/build_lite.sh --list         list targets
# Output: $LITE_OUT/<target>/ (default build/lite/<target>/):
#   ESP32 / C3 / C6 : RTK_Lite_<target>.bin (app), RTK_Lite_<target>_merged_flash_at_0x0.bin, FLASHING.txt
#   RP2040 / RP2350 : RTK_Lite_<target>.uf2 (drag onto the RPI-RP2 / RP2350 drive)
#   nRF52840        : RTK_Lite_<target>.uf2 (UF2 bootloader drive), .zip (adafruit-nrfutil DFU), .hex
#   size.txt        : flash / RAM used and available, from arduino-cli
# Environment: LITE_CONFIG (arduino-cli config from setup-toolchain-lite.sh), LITE_OUT, LITE_CACHE
#              (build cache, default /tmp/rtk-lite-build), JOBS, EXTRA_DEFINES (e.g. -DLITE_NO_EPD).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export PATH="$HOME/.local/bin:$PATH"
TARGETS_FILE="$ROOT/tools/targets_lite.txt"
LITE_CONFIG="${LITE_CONFIG:-$HOME/.arduino-lite/arduino-cli.yaml}"
LITE_OUT="${LITE_OUT:-$ROOT/build/lite}"
LITE_CACHE="${LITE_CACHE:-/tmp/rtk-lite-build}"

list_targets() { grep -v '^\s*#' "$TARGETS_FILE" | grep -v '^\s*$' | cut -d'|' -f1; }
if [ "${1:-}" = "--list" ]; then list_targets; exit 0; fi
if [ $# -eq 0 ]; then echo "usage: $0 <target>|all|--list"; exit 1; fi
if [ "$1" = "all" ]; then set -- $(list_targets); fi
# RTK Lite carries the project version (tools/VERSION, e.g. 3.5u) in Firmware/RTK_Lite/LiteConfig.h
want="$(tr -d '[:space:]' < "$ROOT/tools/VERSION")"
grep -q "define LITE_VERSION \"$want\"" "$ROOT/Firmware/RTK_Lite/LiteConfig.h" || {
  echo "Firmware/RTK_Lite/LiteConfig.h LITE_VERSION does not match tools/VERSION ($want)"; exit 1; }
[ -f "$LITE_CONFIG" ] || "$ROOT/tools/setup-toolchain-lite.sh"
CLI=(arduino-cli --config-file "$LITE_CONFIG")
DATA="$("${CLI[@]}" config get directories.data)"
fails=()
summary="$LITE_OUT/SIZES.md"
mkdir -p "$LITE_OUT"

for target in "$@"; do
  line="$(grep "^$target|" "$TARGETS_FILE" || true)"
  if [ -z "$line" ]; then echo "Unknown target: $target ($0 --list)"; exit 1; fi
  IFS='|' read -r name fqbn defines notes <<< "$line"
  out="$LITE_OUT/$name"; cache="$LITE_CACHE/$name"
  rm -rf "$out"; mkdir -p "$out" "$cache"
  echo "=== RTK Lite: $name ($fqbn)"
  flags="$defines ${EXTRA_DEFINES:-}"
  case "$fqbn" in esp32:*) cxx="-MMD -c $flags"; cc="-MMD -c $flags";; *) cxx="$flags"; cc="$flags";; esac
  if ! "${CLI[@]}" compile --fqbn "$fqbn" ${JOBS:+--jobs "$JOBS"} \
      --library "$ROOT/Firmware/libraries/DiyRtkCore" \
      --build-path "$cache" \
      --build-property "compiler.cpp.extra_flags=$cxx" \
      --build-property "compiler.c.extra_flags=$cc" \
      --warnings default \
      "$ROOT/Firmware/RTK_Lite" > "$out/compile.log" 2>&1; then
    # The nRF52 core's last step (DFU .zip) needs adafruit-nrfutil; the .hex is already built then
    if [[ "$fqbn" == adafruit:* ]] && [ -f "$cache/RTK_Lite.ino.hex" ] && grep -q "nrfutil" "$out/compile.log"; then
      echo "  (adafruit-nrfutil missing: no .zip, the .hex / .uf2 are fine)"
    else
      grep -E "error|Error|undefined reference" "$out/compile.log" | head -n 40 || true
      echo "Build of $name FAILED, full log: $out/compile.log"; fails+=("$name"); continue
    fi
  fi
  grep -E "Sketch uses|Global variables" "$out/compile.log" | tee "$out/size.txt" || true
  base="RTK_Lite_${name}_v${want}"
  case "$fqbn" in
    esp32:*)
      cp "$cache/RTK_Lite.ino.bin" "$out/$base.bin"
      cp "$cache/RTK_Lite.ino.merged.bin" "$out/${base}_merged_flash_at_0x0.bin"
      chip=esp32; case "$fqbn" in *c3*) chip=esp32c3;; *C6*|*c6*) chip=esp32c6;; esac
      cat > "$out/FLASHING.txt" <<TXT
RTK Lite for $name ($chip). Hold BOOT, tap RESET (or plug in with BOOT held), then:
  esptool.py --chip $chip --baud 921600 write_flash 0x0 ${base}_merged_flash_at_0x0.bin
Settings live in NVS: a full erase (esptool.py erase_flash) resets them.
TXT
      ;;
    rp2040:*)
      cp "$cache/RTK_Lite.ino.uf2" "$out/$base.uf2"
      cat > "$out/FLASHING.txt" <<TXT
RTK Lite for $name. Hold BOOTSEL while plugging in USB, then copy $base.uf2 to the RPI-RP2 / RP2350 drive.
TXT
      ;;
    adafruit:*)
      cp "$cache/RTK_Lite.ino.hex" "$out/$base.hex"
      [ -f "$cache/RTK_Lite.ino.zip" ] && cp "$cache/RTK_Lite.ino.zip" "$out/$base.zip"
      uf2="$(ls "$DATA"/packages/adafruit/hardware/nrf52/*/tools/uf2conv/uf2conv.py | head -1)"
      python3 -W ignore "$uf2" -f 0xADA52840 -c -o "$out/$base.uf2" "$out/$base.hex" > /dev/null
      cat > "$out/FLASHING.txt" <<TXT
RTK Lite for $name (nRF52840, SoftDevice S140 6.1.1 already on the board).
UF2: double-tap RESET, a drive appears (T-Echo: TECHOBOOT or similar); copy $base.uf2 onto it.
DFU over USB: adafruit-nrfutil dfu serial -pkg $base.zip -p <port> -b 115200 --singlebank
Over the air: Nordic "nRF Connect" / Adafruit "Bluefruit Connect" DFU with $base.zip (BLE DFU service is built in).
TXT
      ;;
  esac
done

# Size summary for docs/RTK_LITE.md
{
  echo "| Target | Flash used | Flash max | RAM (static) used | RAM max |"
  echo "|---|---|---|---|---|"
  for d in "$LITE_OUT"/*/; do
    n="$(basename "$d")"; [ -f "$d/size.txt" ] || continue
    fu=$(grep -oE "Sketch uses [0-9]+ bytes \([0-9]+%\)" "$d/size.txt" | grep -oE "[0-9]+ bytes \([0-9]+%\)" || true)
    fm=$(grep -oE "Maximum is [0-9]+ bytes" "$d/size.txt" | head -1 | grep -oE "[0-9]+" || true)
    ru=$(grep -oE "Global variables use [0-9]+ bytes \([0-9]+%\)" "$d/size.txt" | grep -oE "[0-9]+ bytes \([0-9]+%\)" || true)
    rm=$(grep -oE "Maximum is [0-9]+ bytes" "$d/size.txt" | tail -1 | grep -oE "[0-9]+" || true)
    echo "| $n | $fu | $fm | $ru | $rm |"
  done
} > "$summary"
cat "$summary"
if [ ${#fails[@]} -gt 0 ]; then echo "FAILED: ${fails[*]}"; exit 1; fi
