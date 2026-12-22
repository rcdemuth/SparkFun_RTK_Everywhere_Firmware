#!/usr/bin/env bash
# Boot a built image in Espressif's QEMU and print the serial log (classic ESP32 targets only).
#   tools/qemu_smoke.sh esp32-devkitc [seconds]
# QEMU has no Wi-Fi/Bluetooth radio, so the boot ends at the Bluetooth controller assert. Everything
# before it (board identify, pins, settings, I2C, GNSS detection) runs as on hardware. LittleFS formatting
# also fails under QEMU (flash erase emulation), so settings are not saved there.
# Needs libsdl2-2.0-0 and libslirp0 (Codespaces: sudo apt-get install -y libsdl2-2.0-0 libslirp0).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
target="${1:-esp32-devkitc}"; secs="${2:-45}"
QDIR="${QEMU_DIR:-$HOME/.cache/esp-qemu}"
REL="esp-develop-9.2.2-20261109"
if [ ! -x "$QDIR/qemu/bin/qemu-system-xtensa" ]; then
  mkdir -p "$QDIR"
  curl -fsSL "https://github.com/espressif/qemu/releases/download/$REL/qemu-xtensa-softmmu-esp_develop_9.2.2_20261109-x86_64-linux-gnu.tar.xz" | tar -xJ -C "$QDIR"
fi
img="$(ls "$ROOT"/build/"$target"/*merged*.bin)"
cp "$img" /tmp/qemu_flash.bin
log="$ROOT/build/$target/qemu.log"
timeout "$secs" "$QDIR/qemu/bin/qemu-system-xtensa" -nographic -machine esp32 -m 4M \
  -drive file=/tmp/qemu_flash.bin,if=mtd,format=raw -serial "file:$log" -monitor none >/dev/null 2>&1 || true
grep -v "task_wdt" "$log" | head -n 120
