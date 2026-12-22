#!/usr/bin/env bash
# One-command firmware build for the DIY builder fork.
#   tools/build.sh                 build the default target (esp32-devkitc)
#   tools/build.sh <target> ...    build named targets
#   tools/build.sh all             build every target in tools/targets.txt
#   tools/build.sh --list          list targets
# Output: build/<target>/ with the app .bin, a merged .bin to flash at 0x0, and flash instructions.
# Environment: VERSION (default tools/VERSION), DEBUG_LEVEL (none|error|verbose), ENABLE_DEVELOPER (true|false),
#              JOBS (parallel compile jobs), SKIP_WEB=1 to skip regenerating form.h.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export PATH="$HOME/.local/bin:$PATH"
cd "$ROOT"

# Version: SparkFun's release number plus "u" (universal), e.g. 3.5u, or 3.5.1u for a DIY-only update on the
# same SparkFun base (docs/FIRMWARE_UPDATES.md)
VERSION="${VERSION:-$(cat tools/VERSION)}"
VERSION="${VERSION#v}"
NUM="${VERSION%%[!0-9.]*}"
SUFFIX="${VERSION#"$NUM"}"
MAJOR="${NUM%%.*}"
REST="${NUM#*.}"
MINOR="${REST%%.*}"
PATCH=0
[ "$REST" != "$MINOR" ] && PATCH="${REST#*.}"
UNIVERSAL=0
[ "$SUFFIX" = "u" ] && UNIVERSAL=1
DEBUG_LEVEL="${DEBUG_LEVEL:-none}"
ENABLE_DEVELOPER="${ENABLE_DEVELOPER:-false}"
TARGETS_FILE="$ROOT/tools/targets.txt"

list_targets() { grep -v '^\s*#' "$TARGETS_FILE" | grep -v '^\s*$' | cut -d'|' -f1; }

if [ "${1:-}" = "--list" ]; then list_targets; exit 0; fi
if [ $# -eq 0 ]; then set -- esp32-devkitc; fi
if [ "$1" = "all" ]; then set -- $(list_targets); fi

command -v arduino-cli >/dev/null || "$ROOT/tools/setup-toolchain.sh"

# Regenerate the Web Config payload (same steps as upstream Firmware/Dockerfile)
python3 "$ROOT/tools/gen_board_profiles.py" >/dev/null
if [ "${SKIP_WEB:-0}" != "1" ]; then
  ( cd Firmware/Tools
    python3 generate_settings_defaults_js.py ../RTK_Everywhere/settings.h \
      ../RTK_Everywhere/AP-Config/src/settingsDefaults.js ../RTK_Everywhere/webConfigOptimizedSettings.h
    python3 index_html_zipper.py ../RTK_Everywhere/AP-Config/index.html ../RTK_Everywhere/form.h
    python3 main_js_zipper.py ../RTK_Everywhere/AP-Config/src/main.js ../RTK_Everywhere/form.h
    python3 settings_defaults_js_zipper.py ../RTK_Everywhere/AP-Config/src/settingsDefaults.js ../RTK_Everywhere/form.h ) >/dev/null
fi

DATA="$(arduino-cli config get directories.data)"
CORE_DIR="$(ls -d "$DATA"/packages/esp32/hardware/esp32/* | head -1)"
cp Firmware/RTKEverywhere.csv Firmware/RTKEverywhere_8MB.csv Firmware/partitions/*.csv "$CORE_DIR/tools/partitions/"

for target in "$@"; do
  line="$(grep "^$target|" "$TARGETS_FILE" || true)"
  [ -z "$line" ] && line="$(python3 "$ROOT/tools/target_for_board.py" "$target" 2>/dev/null || true)" # any board in tools/boards.json
  if [ -z "$line" ]; then echo "Unknown target: $target (tools/build.sh --list)"; exit 1; fi
  IFS='|' read -r name fqbn partitions maxsize defines notes <<< "$line"
  fqbn="${fqbn//DEBUGLEVEL/$DEBUG_LEVEL}"
  out="$ROOT/build/$name"
  rm -rf "$out"; mkdir -p "$out"
  echo "=== Building $name ($fqbn, $partitions) v$VERSION"
  flags="-MMD -c -DFIRMWARE_VERSION_MAJOR=$MAJOR -DFIRMWARE_VERSION_MINOR=$MINOR -DFIRMWARE_VERSION_PATCH=$PATCH"
  flags="$flags -DFIRMWARE_VERSION_UNIVERSAL=$UNIVERSAL -DENABLE_DEVELOPER=$ENABLE_DEVELOPER"
  flags="$flags \"-DPOINTPERFECT_IP_TOKEN=${POINTPERFECT_IP_TOKEN:-0xAA,0xBB,0xCC,0xDD,0x00,0x11,0x22,0x33,0x0A,0x0B,0x0C,0x0D,0x00,0x01,0x02,0x03}\""
  flags="$flags \"-DPOINTPERFECT_RTCM_TOKEN=${POINTPERFECT_RTCM_TOKEN:-0xAA,0xBB,0xCC,0xDD,0x00,0x11,0x22,0x33,0x0A,0x0B,0x0C,0x0D,0x00,0x01,0x02,0x03}\""
  for d in $defines; do flags="$flags $d"; done
  arduino-cli compile --fqbn "$fqbn" \
    ${JOBS:+--jobs "$JOBS"} \
    --library "$ROOT/Firmware/libraries/DiyRtkCore" \
    --build-path "$ROOT/build/.cache/$name" \
    --build-property "build.partitions=$partitions" \
    --build-property "upload.maximum_size=$maxsize" \
    --build-property "compiler.cpp.extra_flags=$flags" \
    --warnings default \
    Firmware/RTK_Everywhere/RTK_Everywhere.ino > "$out/compile.log" 2>&1 || {
      grep -E "error|Error|undefined reference" "$out/compile.log" | head -n 60
      echo "Build of $name FAILED, full log: $out/compile.log"; exit 1; }
  grep -E "Sketch uses|Global variables" "$out/compile.log" || true
  b="$ROOT/build/.cache/$name"
  base="RTK_Everywhere_DIY_${name}_v${MAJOR}_${MINOR}"
  [ "$PATCH" != "0" ] && base="${base}_${PATCH}"
  base="${base}${SUFFIX}"
  cp "$b/RTK_Everywhere.ino.bin" "$out/$base.bin"
  cp "$b/RTK_Everywhere.ino.merged.bin" "$out/${base}_merged_flash_at_0x0.bin"
  cp "$b/RTK_Everywhere.ino.bootloader.bin" "$out/bootloader.bin"
  cp "$b/RTK_Everywhere.ino.partitions.bin" "$out/partitions.bin"
  cp "$b/RTK_Everywhere.ino.elf" "$out/$base.elf"
  chip="esp32"; boot="0x1000"
  case "$fqbn" in *esp32s3*) chip="esp32s3"; boot="0x0";; esac
  size=$(stat -c %s "$out/$base.bin")
  cat > "$out/FLASHING.txt" <<TXT
RTK Everywhere DIY builder firmware v$VERSION for $name
$notes

Easiest: flash the merged image at 0x0 (erases nothing else):
  esptool.py --chip $chip --baud 921600 write_flash 0x0 ${base}_merged_flash_at_0x0.bin
or use https://espressif.github.io/esptool-js/ with the same file at address 0x0.

Separate images: bootloader.bin at $boot, partitions.bin at 0x8000, $base.bin at 0x10000.
Over-the-air / Web Config upload: use $base.bin (boards with 8 MB or more flash only).
App size: $size bytes (limit $maxsize).
TXT
  echo "    -> $out ($size bytes of $maxsize)"
done
