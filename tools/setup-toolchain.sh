#!/usr/bin/env bash
# Install the exact toolchain RTK Everywhere v3.5 uses (arduino-cli + esp32 core 3.0.7 +
# pinned libraries + SparkFun's libbt/mbedtls patches). Mirrors Firmware/Dockerfile.
# Safe to re-run. Used by the devcontainer, CI and tools/build.sh.
set -euo pipefail
CORE_VERSION="${CORE_VERSION:-3.0.7}"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN_DIR="${BIN_DIR:-$HOME/.local/bin}"
mkdir -p "$BIN_DIR"
export PATH="$BIN_DIR:$PATH"

if ! command -v arduino-cli >/dev/null; then
  curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | BINDIR="$BIN_DIR" sh
fi

arduino-cli config init --overwrite \
  --additional-urls https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json >/dev/null
arduino-cli config set library.enable_unsafe_install true
arduino-cli core update-index
arduino-cli lib update-index
arduino-cli core list | grep -q "esp32:esp32 *${CORE_VERSION}" || arduino-cli core install "esp32:esp32@${CORE_VERSION}"

LIBS=(
  "ESP32Time@2.0.0"
  "JC_Button@2.1.2"
  "PubSubClient@2.8.0"
  "SdFat@2.1.1"
  "SparkFun MAX1704x Fuel Gauge Arduino Library@1.0.4"
  "SparkFun u-blox GNSS v3@3.1.14"
  "SparkFun Qwiic OLED Arduino Library@1.0.15"
  "SSLClientESP32@2.0.0"
  "SparkFun BQ40Z50 Battery Manager Arduino Library@1.0.0"
  "ArduinoMqttClient@0.1.8"
  "SparkFun u-blox PointPerfect Library@1.11.4"
  "SparkFun IM19 IMU Arduino Library@1.1.1"
  "SparkFun UM980 Triband RTK GNSS Arduino Library@2.0.3"
  "SparkFun LG290P Quadband RTK GNSS Arduino Library@3.1.1"
  "SparkFun I2C Expander Arduino Library@1.0.1"
  "SparkFun SSD168x I2C Interface Library@1.0.1"
  "ArduinoJson@7.4.2"
  "SparkFun Extensible Message Parser@2.0.2"
  "SparkFun Toolkit@1.0.6"
)
# DIY builder hardware: displays, touch, LEDs, LoRa radios (versions: docs/UPSTREAMS.md, docs/MEMORY.md).
# GFX Library for Arduino stays at 1.5.0: 1.5.1 and later do not compile on core 3.0.7.
DIY_LIBS=(
  "U8g2@2.36.19"
  "GFX Library for Arduino@1.5.0"
  "Adafruit GFX Library@2.0.1"
  "Adafruit BusIO@1.17.4"
  "GxEPD2@1.6.9"
  "heltec-eink-modules@4.6.0"
  "hd44780@1.3.2"
  "RadioLib@7.8.1"
  "Adafruit NeoPixel@1.16.0"
  "Adafruit DotStar@1.2.5"
)
for l in "${LIBS[@]}"; do arduino-cli lib install "$l" >/dev/null; done
for l in "${DIY_LIBS[@]}"; do arduino-cli lib install --no-deps "$l" >/dev/null; done

LIBDIR="$(arduino-cli config get directories.user)/libraries"
if [ ! -d "$LIBDIR/ESP32_BleSerial" ]; then
  arduino-cli lib install --git-url https://github.com/sparkfun/ESP32_BleSerial.git
fi
# Same patch as upstream Dockerfile: remove BLE multiple write characteristics
sed -i 's|^\(\s*\)txCharacteristic->setWriteNoResponseProperty(true)|\1//txCharacteristic->setWriteNoResponseProperty(true)|' \
  "$LIBDIR/ESP32_BleSerial/src/BleBufferedSerial.cpp" || true

DATA="$(arduino-cli config get directories.data)"
# Patch libmbedtls and libbt (ESP32 classic only), as upstream does
LIBS_ROOT="$DATA/packages/esp32/tools/esp32-arduino-libs"
IDF="$(ls "$LIBS_ROOT" | grep idf-release | head -1)"
for f in libmbedtls.a libmbedtls_2.a libmbedcrypto.a libmbedx509.a libbt.a; do
  cp "$REPO_ROOT/Firmware/RTK_Everywhere/Patch/$f" "$LIBS_ROOT/$IDF/esp32/lib/$f"
done
# Custom partition tables
PARTS="$DATA/packages/esp32/hardware/esp32/${CORE_VERSION}/tools/partitions"
cp "$REPO_ROOT"/Firmware/RTKEverywhere*.csv "$PARTS/"
for f in "$REPO_ROOT"/Firmware/partitions/*.csv; do [ -e "$f" ] && cp "$f" "$PARTS/"; done
pip install --quiet --user esptool 2>/dev/null || pip install --quiet --break-system-packages esptool 2>/dev/null || true
echo "Toolchain ready: esp32 core ${CORE_VERSION}, IDF ${IDF}"
