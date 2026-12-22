#!/usr/bin/env python3
"""Single specification of every diy* setting of the RTK Everywhere DIY builder.

Generates:
  Firmware/RTK_Everywhere/DiySettingsFields.h   members included inside `struct Settings` (settings.h)
  Firmware/RTK_Everywhere/DiySettingsTable.h    rows included inside `rtkSettingsEntries[]` (settings.h)
  Firmware/RTK_Everywhere/AP-Config/index.html  the DIY Hardware card between the DIY-GENERATED markers
Board defaults come from tools/boards.json through Board_Profiles.h macros:
  pins  -> DIY_PIN_<KEY>_DEFAULT      hw values -> DIY_HW_<KEY>_DEFAULT
Run by tools/gen_board_profiles.py (and so by tools/build.sh).
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))

GNSS = ["Auto-detect (LG290P, ZED-F9P/X20P, UM98x)", "Quectel LG290P / LG580P / LG680P", "Unicore UM980 / UM981S / UM982 / UM960",
        "u-blox ZED-F9P", "u-blox ZED-X20P", "Septentrio mosaic-X5", "Bynav M10/M20/M21/M22, WitMotion WTRTK-M",
        "ComNav / SinoGNSS K802/K803/K827/K9xx", "Allystar TAU1312 / TAU1308", "SkyTraq PX1122R / PX1172R(H)",
        "Quectel LC29H (DA/EA/BA)", "Other NMEA receiver (no configuration)", "Quectel LG69T (AM/AP)",
        "ST Teseo-LIV4F (DGNSS, not RTK)", "ICOE CM260R", "NavSpark NS-HP-GL / NS-HP-5"]
IMU = ["None", "FMI IM19 (UART)", "Receiver internal tilt (UM981S)", "Hipnuc CH040 / HI12 / CH010 (UART)",
       "WitMotion HWT901B / WT901C (UART)", "BNO085 / BNO086 UART-RVC (bubble level grade)", "Yesense YIS130 / YIS100 (UART, experimental)",
       "ST ISM330DHCX / ASM330LHHX / LSM6DSOX (I2C)", "ST LSM6DSV16X (I2C)", "TDK ICM-42688-P (I2C)", "TDK ICM-20948 (I2C)",
       "BNO085 / BNO086 (I2C, SH-2)", "MPU-6050 / MPU-6500 / MPU-9250 (I2C)"]
DISPLAY = ["None", "OLED 128x64 (SparkFun screens)", "OLED 64x48 (SparkFun screens)", "SSD1306 128x64 I2C OLED",
           "SH1106 128x64 I2C OLED (1.3 in)", "SSD1306 72x40 I2C OLED (0.42 in)", "SSD1306 128x32 I2C OLED",
           "SSD1315 128x64 OLED (keypad / encoder boards)", "ILI9341 240x320 SPI TFT", "ILI9342C 320x240 SPI TFT (M5Stack)",
           "ST7789 240x320 SPI TFT", "ST7789 135x240 SPI TFT (T-Display)", "ST7789 172x320 SPI TFT (Waveshare 1.47)",
           "ST7789 170x320 parallel TFT (T-Display-S3)", "ST7735S 128x160 SPI TFT", "E-paper 2.13 in SSD1680",
           "E-paper 1.54 in SSD1681", "E-paper 2.9 in SSD1680", "LCD 1602 I2C (PCF8574)", "LCD 1602 parallel 4-bit",
           "E-paper 2.13 in Heltec V1.1+", "ST7796 320x480 SPI TFT (3.5 in CYD)"]
TOUCH = ["None", "XPT2046 resistive (SPI)", "FT6336 / FT5x06 capacitive (I2C 0x38)", "CST816 capacitive (I2C 0x15)",
         "GT911 capacitive (I2C 0x5D / 0x14)"]
LORA = ["None", "SX1262 (SPI)", "SX1276 / SX1278 (SPI)", "EBYTE E22 (UART)", "EBYTE E32 (UART)", "REYAX RYLR998 / RYLR896 (UART)"]
BTN = ["None", "Power / sleep", "Menu next", "Menu previous", "Menu select", "Menu back", "Rover / Base switch",
       "Bluetooth mode switch", "Bluetooth pairing", "Firmware update (Web Config)", "Mark waypoint", "Restart tilt alignment",
       "Wi-Fi AP on/off", "Display backlight", "Restart base survey-in"]
LED = ["None", "Power / battery", "Bluetooth", "RTK fix", "Corrections (NTRIP / radio)", "Rover / Base mode",
       "Base broadcasting", "SD logging", "Wi-Fi", "Heartbeat", "Tilt"]
STRIP = ["None", "WS2812B", "SK6812", "APA102"]
POWER = ["None", "Heltec Vext (enable pin, low = on)", "Enable pin high (LilyGO PIN_POWER_ON)", "M5Stack CoreS3 (AXP2101 + AW9523B)",
         "M5Stack Core2 (AXP192 / AXP2101)", "LilyGO T-Beam Supreme (AXP2101)"]
I2CBUS = ["Main I2C bus", "Second I2C bus"]
HEADING = ["Auto", "GNSS motion (rock the pole or walk)", "Dual-antenna receiver only"]

# (name, ctype, rtkType, qualifier, default C expr, group, label, kind, options, help)
#  kind: pin | select | number | float | check
S = []


def pin(key, label, group, help=""):
    macro = "DIY_PIN_" + re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", key).upper() + "_DEFAULT"
    S.append(("diyPin" + key[0].upper() + key[1:], "int8_t", "_int8_t", 0, macro, group, label, "pin", None,
              help or "ESP32 GPIO number. -1 = not connected. Takes effect after a reboot."))


def hw(key, ctype, rtk, label, group, kind, options=None, help="", qual=0, fallback=None):
    macro = "DIY_HW_" + re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", key).upper() + "_DEFAULT"
    S.append(("diy" + key[0].upper() + key[1:], ctype, rtk, qual, macro, group, label, kind, options, help))


def plain(name, ctype, rtk, default, label, group, kind, options=None, help="", qual=0):
    S.append((name, ctype, rtk, qual, default, group, label, kind, options, help))


# --- GNSS
plain("diyGnssType", "uint8_t", "_uint8_t", "DIY_GNSS_TYPE_DEFAULT", "Receiver", "GNSS receiver", "select", GNSS,
      "Auto-detect finds LG290P, ZED-F9P/X20P (needs I2C) and UM98x. Pick the receiver for anything else.")
plain("diyGnssBaud", "uint32_t", "_uint32_t", "0", "ESP32 to receiver baud (0 = default)", "GNSS receiver", "number")
hw("gnssUart", "uint8_t", "_uint8_t", "Receiver UART wired to the ESP32", "GNSS receiver", "number",
   help="The receiver's own COM/UART number (1-3) connected to the ESP32. Waveshare LG290P header: 2 or 3.")
plain("diyGnssRadioUart", "uint8_t", "_uint8_t", "0", "Receiver UART wired to a radio (0 = none)", "GNSS receiver", "number")
for k, l in [("gnssTx", "GNSS TX (ESP32 TX to receiver RX)"), ("gnssRx", "GNSS RX (receiver TX to ESP32 RX)"),
             ("gnssReset", "GNSS reset (active low)"), ("gnssPps", "GNSS PPS")]:
    pin(k, l, "GNSS receiver")
# --- Buses
pin("sdCd", "microSD card detect", "Buses and microSD", "Card-detect switch of the socket. -1 = detect the card in software.")
hw("sdCdActiveHigh", "bool", "_bool", "Card detect reads HIGH with a card", "Buses and microSD", "check")
for k, l in [("i2cSda", "I2C SDA (Qwiic / Grove / StemmaQT)"), ("i2cScl", "I2C SCL"),
             ("i2c2Sda", "Second I2C SDA (onboard display / touch / power chip)"), ("i2c2Scl", "Second I2C SCL"),
             ("sdCs", "microSD CS"),
             ("spiSck", "SPI SCK (microSD)"), ("spiMosi", "SPI MOSI (microSD)"), ("spiMiso", "SPI MISO (microSD)")]:
    pin(k, l, "Buses and microSD")
plain("diyFuelGauge", "bool", "_bool", "true", "Look for a MAX17048 fuel gauge on I2C", "Power and battery", "check")
# --- Power
hw("powerType", "uint8_t", "_uint8_t", "Board power controller", "Power and battery", "select", POWER,
   "Rails, PMIC and IO expander the board needs before its display, LoRa, GNSS or SD work.")
pin("powerEnable", "Power enable pin (Vext / PIN_POWER_ON / I2C_POWER)", "Power and battery",
    "Driven to its on level at boot: low for Heltec Vext, high otherwise.")
pin("powerEnable2", "Second power enable pin (same level)", "Power and battery",
    "For example the Feather S3 NeoPixel power (GPIO21) or the T-Beam Supreme L76K wake-up (GPIO7).")
pin("batteryAdc", "Battery voltage ADC", "Power and battery")
pin("batteryEnable", "Battery divider enable pin", "Power and battery", "Heltec ADC_Ctrl, T-Display ADC_EN. -1 = none.")
hw("batteryEnableActiveHigh", "bool", "_bool", "Battery divider enable is active high", "Power and battery", "check",
   help="Heltec V3.0/V3.1 and Wireless Paper: low enables. Heltec V3.2 and T-Display: high enables.")
hw("batteryDividerRatio", "float", "_float", "Battery divider ratio (Vbat / Vadc)", "Power and battery", "float", qual=2,
   help="100k/100k = 2.0. Used only when no MAX17048 answers.")
pin("chargerStat", "Charger STAT (low = charging)", "Power and battery")
# --- IMU
plain("diyImuType", "uint8_t", "_uint8_t", "DIY_IMU_TYPE_DEFAULT", "IMU", "IMU and tilt", "select", IMU,
      "Tilt also needs Enable Tilt Compensation and the pole length under Instrument Configuration.")
plain("diyImuBaud", "uint32_t", "_uint32_t", "0", "IMU baud (0 = default)", "IMU and tilt", "number")
pin("imuTx", "IMU TX (ESP32 TX to IMU RX)", "IMU and tilt")
pin("imuRx", "IMU RX (IMU TX to ESP32 RX)", "IMU and tilt")
for ax in "Roll", "Pitch", "Yaw":
    plain("diyImuMount" + ax, "float", "_float", "0.0", "IMU mount " + ax.lower() + " (deg)", "IMU and tilt", "float",
          help="0/0/0 = IMU board flat, component side up, X arrow toward the front mark.", qual=1)
plain("diyHeadingSource", "uint8_t", "_uint8_t", "0", "Heading source", "IMU and tilt", "select", HEADING)
plain("diyTiltMaxDeg", "float", "_float", "30.0", "Maximum tilt (deg)", "IMU and tilt", "float", qual=1)
plain("diyMotionHeadingMinSpeed", "float", "_float", "0.3", "Walking heading minimum speed (m/s)", "IMU and tilt", "float", qual=2)
for ax in "X", "Y", "Z":
    plain("diyAccelBias" + ax, "float", "_float", "0.0", "Accelerometer bias " + ax + " (m/s2)", "IMU and tilt", "float", qual=4,
          help="Set by the 6-position calibration (serial System menu w, item 13).")
for ax in "X", "Y", "Z":
    plain("diyAccelScale" + ax, "float", "_float", "1.0", "Accelerometer scale " + ax, "IMU and tilt", "float", qual=4)
# --- Display
hw("displayType", "uint8_t", "_uint8_t", "Display", "Display and touch", "select", DISPLAY)
hw("displayRotation", "uint8_t", "_uint8_t", "Rotation (0-3)", "Display and touch", "number")
hw("displayI2cAddr", "uint8_t", "_uint8_t", "I2C address (decimal, 0 = default)", "Display and touch", "number",
   help="OLED 60 (0x3C) or 61 (0x3D); LCD backpack 39 (0x27) or 63 (0x3F). 0 = default / auto.")
hw("displayInvert", "bool", "_bool", "Invert colours (IPS TFT)", "Display and touch", "check")
hw("displayI2cBus", "uint8_t", "_uint8_t", "I2C display bus", "Display and touch", "select", I2CBUS)
for k, l in [("dispCs", "Display CS (LCD 1602 parallel: EN)"), ("dispDc", "Display DC (LCD 1602 parallel: RS)"),
             ("dispRst", "Display reset"), ("dispBusy", "E-paper BUSY"), ("dispBl", "Backlight"),
             ("dispSck", "Display SPI SCK"), ("dispMosi", "Display SPI MOSI"), ("dispMiso", "Display SPI MISO"),
             ("dispWr", "Parallel TFT WR"), ("dispRd", "Parallel TFT RD"),
             ("lcdD4", "LCD 1602 parallel D4"), ("lcdD5", "LCD 1602 parallel D5"), ("lcdD6", "LCD 1602 parallel D6"),
             ("lcdD7", "LCD 1602 parallel D7")]:
    pin(k, l, "Display and touch")
hw("dispBlActiveLow", "bool", "_bool", "Backlight is active low", "Display and touch", "check")
hw("touchType", "uint8_t", "_uint8_t", "Touch", "Display and touch", "select", TOUCH)
hw("touchI2cBus", "uint8_t", "_uint8_t", "Touch I2C bus", "Display and touch", "select", I2CBUS)
for k, l in [("touchCs", "Touch CS (XPT2046)"), ("touchIrq", "Touch IRQ"), ("touchRst", "Touch reset"),
             ("touchSck", "Touch SPI SCK (XPT2046, bit-banged)"), ("touchMosi", "Touch SPI MOSI"),
             ("touchMiso", "Touch SPI MISO")]:
    pin(k, l, "Display and touch")
# --- Buttons, encoder, keypad, LEDs
pin("button", "Mode button (upstream behaviour)", "Buttons and LEDs")
for i in range(4):
    pin("btn%d" % i, "Button %d" % (i + 1), "Buttons and LEDs")
    hw("btnFunc%d" % i, "uint8_t", "_uint8_t", "Button %d function" % (i + 1), "Buttons and LEDs", "select", BTN)
hw("btnActiveHighMask", "uint8_t", "_uint8_t", "Buttons that read HIGH when pressed (bit mask, button 1 = 1)",
   "Buttons and LEDs", "number", help="Normally-closed switches to ground, or switches to 3.3 V. Default: pressed = LOW.")
hw("btnLatchMask", "uint8_t", "_uint8_t", "Latching switches (bit mask): act on the position", "Buttons and LEDs",
   "number", help="Toggle, rocker, slide and key switches. Rover/Base: on = Base. Wi-Fi AP: on = Web Config. Screen: on = off.")
hw("btnDebounceMs", "uint8_t", "_uint8_t", "Button debounce (ms)", "Buttons and LEDs", "number")
hw("btnPullDownMask", "uint8_t", "_uint8_t", "Buttons with the internal pull-down (bit mask)", "Buttons and LEDs",
   "number", help="For switches to 3.3 V. Default: internal pull-up.")
for k, l in [("encA", "Rotary encoder A (EC11)"), ("encB", "Rotary encoder B"), ("encBtn", "Rotary encoder push")]:
    pin(k, l, "Buttons and LEDs")
hw("keypadI2cAddr", "uint8_t", "_uint8_t", "I2C keypad address (decimal, 0 = GPIO keypad)", "Buttons and LEDs",
   "number", help="4x4 keypad on a PCF8574 (rows P0-P3, columns P4-P7), e.g. 32 (0x20) or 56 (0x38), on the main I2C bus.")
for i in range(4):
    pin("keyR%d" % i, "Keypad row %d" % (i + 1), "Buttons and LEDs")
for i in range(4):
    pin("keyC%d" % i, "Keypad column %d" % (i + 1), "Buttons and LEDs")
pin("statusLed", "Status LED (Bluetooth blink)", "Buttons and LEDs")
hw("statusLedActiveLow", "bool", "_bool", "Status LED is active low", "Buttons and LEDs", "check")
for i in range(4):
    pin("led%d" % i, "LED %d" % (i + 1), "Buttons and LEDs")
    hw("ledFunc%d" % i, "uint8_t", "_uint8_t", "LED %d function" % (i + 1), "Buttons and LEDs", "select", LED)
hw("ledActiveLowMask", "uint8_t", "_uint8_t", "Active-low LEDs (bit mask, LED1 = 1)", "Buttons and LEDs", "number")
pin("beeper", "Beeper / speaker (tone)", "Buttons and LEDs", "Passive buzzer or speaker amplifier input (CYD: GPIO26). Uses the upstream beeps.")
hw("stripType", "uint8_t", "_uint8_t", "Addressable LED strip", "Buttons and LEDs", "select", STRIP)
pin("stripData", "Strip data", "Buttons and LEDs")
pin("stripClk", "Strip clock (APA102)", "Buttons and LEDs")
hw("stripCount", "uint8_t", "_uint8_t", "Strip LED count", "Buttons and LEDs", "number",
   help="Pixel 1 = RTK fix, 2 = Bluetooth, 3 = corrections, 4 = battery, 5 = tilt, 6 = base.")
# --- LoRa
hw("loraType", "uint8_t", "_uint8_t", "LoRa radio", "LoRa corrections link", "select", LORA,
   help="Base: sends the receiver's RTCM. Rover: receives it and feeds the receiver (corrections source 'LoRa').")
plain("diyLoraEnable", "bool", "_bool", "true", "Use the LoRa link", "LoRa corrections link", "check")
for k, l in [("loraCs", "LoRa CS / NSS"), ("loraRst", "LoRa reset"), ("loraDio1", "LoRa DIO1 / IRQ (SX1276: DIO0)"),
             ("loraBusy", "LoRa BUSY (SX1262; SX1276: DIO1)"), ("loraSck", "LoRa SPI SCK"), ("loraMosi", "LoRa SPI MOSI"),
             ("loraMiso", "LoRa SPI MISO"), ("loraTx", "LoRa module TX (ESP32 TX to module RX)"),
             ("loraRx", "LoRa module RX (module TX to ESP32 RX)"), ("loraM0", "EBYTE M0"), ("loraM1", "EBYTE M1")]:
    pin(k, l, "LoRa corrections link")
plain("diyLoraFreqMhz", "float", "_float", "915.0", "Frequency (MHz)", "LoRa corrections link", "float", qual=3,
      help="US 902-928 MHz, EU 863-870 MHz. See docs/hardware/LORA_RADIOS.md for legal limits.")
plain("diyLoraPowerDbm", "int8_t", "_int8_t", "10", "TX power (dBm)", "LoRa corrections link", "number",
      help="Check your region's limits (US Part 15: docs/hardware/LORA_RADIOS.md).")
plain("diyLoraSf", "uint8_t", "_uint8_t", "7", "Spreading factor", "LoRa corrections link", "number",
      help="SF7 at 250 kHz carries 1 Hz dual-band MSM4 (docs/hardware/LORA_RADIOS.md).")
plain("diyLoraBwKhz", "uint16_t", "_uint16_t", "250", "Bandwidth (kHz)", "LoRa corrections link", "number")
plain("diyLoraCr", "uint8_t", "_uint8_t", "5", "Coding rate (5-8 = 4/5-4/8)", "LoRa corrections link", "number")
plain("diyLoraSyncWord", "uint8_t", "_uint8_t", "18", "Sync word (decimal, 18 = 0x12 private)", "LoRa corrections link", "number")
plain("diyLoraDutyPct", "uint8_t", "_uint8_t", "0", "Transmit duty-cycle limit (%, 0 = none)", "LoRa corrections link", "number",
      help="EU 869.4-869.65 MHz: 10. The base drops packets above the limit.")
plain("diyLoraChannel", "uint8_t", "_uint8_t", "65", "EBYTE channel (E22-900: 850.125 MHz + channel)", "LoRa corrections link", "number")
plain("diyLoraAirRate", "uint8_t", "_uint8_t", "7", "EBYTE air rate code (E22: 7 = 62.5 kbps)", "LoRa corrections link", "number")
plain("diyLoraAddress", "uint16_t", "_uint16_t", "0", "EBYTE / REYAX address", "LoRa corrections link", "number")
plain("diyLoraNetworkId", "uint8_t", "_uint8_t", "18", "REYAX network ID", "LoRa corrections link", "number")
plain("diyLoraConfigure", "bool", "_bool", "true", "Write the module parameters at start-up", "LoRa corrections link", "check")
plain("diyLoraUartOnGnss", "bool", "_bool", "false", "UART radio is wired to the receiver's radio UART", "LoRa corrections link", "check",
      help="EBYTE only. The receiver's radio UART (GNSS receiver section) carries the RTCM; the ESP32 only sets M0/M1.")
hw("loraTcxoV", "float", "_float", "TCXO voltage (0 = crystal)", "LoRa corrections link", "float", qual=1)
plain("diyLoraUartBaud", "uint32_t", "_uint32_t", "115200", "UART radio baud", "LoRa corrections link", "number")

# Values for hw (board-dependent) settings when the board profile does not set them
HW_FALLBACK = {"gnssUart": "1", "powerType": "0", "batteryDividerRatio": "2.0", "batteryEnableActiveHigh": "true",
               "displayType": "0", "displayRotation": "0", "displayI2cAddr": "0", "displayInvert": "false",
               "displayI2cBus": "0", "dispBlActiveLow": "false", "touchType": "0", "touchI2cBus": "0",
               "statusLedActiveLow": "false", "ledActiveLowMask": "0", "stripType": "0", "stripCount": "0",
               "loraType": "0", "loraTcxoV": "0.0", "sdCdActiveHigh": "false", "btnLatchMask": "0", "btnDebounceMs": "30",
               "btnPullDownMask": "0", "btnActiveHighMask": "0", "keypadI2cAddr": "0"}
for _i in range(4):
    HW_FALLBACK["btnFunc%d" % _i] = "0"
    HW_FALLBACK["ledFunc%d" % _i] = "0"

GROUP_ORDER = ["GNSS receiver", "IMU and tilt", "Display and touch", "Buttons and LEDs", "LoRa corrections link",
               "Power and battery", "Buses and microSD"]


def hw_keys():
    """Board-default keys used by Board_Profiles.h: (kind, key, base macro without _DEFAULT, ctype, fallback)."""
    out = []
    for name, ctype, rtk, q, d, g, l, kind, opts, h in S:
        if d.startswith("DIY_PIN_") or d.startswith("DIY_HW_"):
            key = name[6:] if name.startswith("diyPin") else name[3:]
            key = key[0].lower() + key[1:]
            isPin = d.startswith("DIY_PIN_")
            out.append(("pin" if isPin else "hw", key, d[:-len("_DEFAULT")], ctype, "-1" if isPin else HW_FALLBACK[key]))
    return out


def c_value(ctype, v):
    if isinstance(v, bool):
        return "true" if v else "false"
    if ctype == "float":
        return repr(float(v))
    return str(int(v))


def write_if_changed(path, content):
    """Write atomically, and only when the content changed (parallel builds run the generators too)."""
    try:
        if open(path, encoding="utf-8", newline="").read() == content:
            return
    except FileNotFoundError:
        pass
    tmp = "%s.%d.tmp" % (path, os.getpid())
    with open(tmp, "w", encoding="utf-8", newline="") as f:
        f.write(content)
    os.replace(tmp, path)


def generate():
    fw = os.path.join(ROOT, "Firmware", "RTK_Everywhere")
    hdr = "// GENERATED by tools/diy_settings.py - do not edit. Board defaults: tools/boards.json -> Board_Profiles.h\n"
    fields = [hdr, "// DIY builder settings (RTK_DIY only). Pin changes take effect after a reboot. -1 = not connected.\n"]
    rows = [hdr]
    for name, ctype, rtk, q, d, g, l, kind, opts, h in S:
        fields.append(f"{ctype} {name} = {d}; // {l}\n")
        rows.append(f"{{ 1, 1, 0, 0, 0, 0, 0, NON, 0, {rtk}, {q}, & settings.{name}, \"{name}\", nullptr, }},\n")
    write_if_changed(os.path.join(fw, "DiySettingsFields.h"), "".join(fields))
    write_if_changed(os.path.join(fw, "DiySettingsTable.h"), "".join(rows))

    # Serial menu (DIY.ino menuDiyHardware): groups, labels and option names
    m = [hdr, "#ifndef __DIY_SETTINGS_MENU_H__\n#define __DIY_SETTINGS_MENU_H__\n",
         "enum DIY_MENU_KIND_e { DIY_KIND_PIN, DIY_KIND_SELECT, DIY_KIND_NUMBER, DIY_KIND_FLOAT, DIY_KIND_CHECK };\n",
         "struct DiyMenuItem\n{\n    const char *name;\n    const char *label;\n    uint8_t group;\n    uint8_t kind;\n"
         "    const char *const *options;\n    uint8_t optionCount;\n};\n",
         "static const char *const diyMenuGroups[] = {" + ", ".join('"%s"' % g for g in GROUP_ORDER) + "};\n",
         "static const int diyMenuGroupCount = %d;\n" % len(GROUP_ORDER)]
    kinds = {"pin": "DIY_KIND_PIN", "select": "DIY_KIND_SELECT", "number": "DIY_KIND_NUMBER", "float": "DIY_KIND_FLOAT",
             "check": "DIY_KIND_CHECK"}
    optnames = {}
    for name, ctype, rtk, q, d, g, l, kind, opts, h in S:
        if opts:
            key = id(opts)
            if key not in optnames:
                optnames[key] = "diyOpt%d" % len(optnames)
                m.append("static const char *const %s[] = {%s};\n" % (optnames[key], ", ".join('"%s"' % o.replace('"', '\\"') for o in opts)))
    m.append("static const DiyMenuItem diyMenuItems[] = {\n")
    for name, ctype, rtk, q, d, g, l, kind, opts, h in S:
        m.append('    {"%s", "%s", %d, %s, %s, %d},\n' % (name, l.replace('"', '\\"'), GROUP_ORDER.index(g), kinds[kind],
                                                       optnames[id(opts)] if opts else "nullptr", len(opts) if opts else 0))
    m.append("};\nstatic const int diyMenuItemCount = sizeof(diyMenuItems) / sizeof(diyMenuItems[0]);\n#endif\n")
    write_if_changed(os.path.join(fw, "DiySettingsMenu.h"), "".join(m))

    # Web Config card
    def esc(t):
        return t.replace('"', "&quot;")

    html = ["        <!-- DIY-GENERATED-START (tools/diy_settings.py) -->\n",
            '        <div id="diyHardwareConfig" style="display:none">\n',
            '        <div class="d-grid gap-2">\n',
            '            <button class="btn btn-primary mt-3 toggle-btn" type="button" data-toggle="collapse"\n',
            '                data-target="#collapseDiyHardwareConfig" aria-expanded="false" aria-controls="collapseDiyHardwareConfig">\n',
            '                DIY Hardware <i id="diyHardwareCaret" class="caret-icon bi icon-caret-down"></i>\n',
            '            </button>\n        </div>\n',
            '        <div class="collapse" id="collapseDiyHardwareConfig">\n            <div class="card card-body">\n',
            '                <p>Board: <b><span id="diyBoardNameText"></span></b> (<span id="diyBoardIdText"></span>, <span id="diyChipText"></span>)<br>\n',
            '                Bluetooth: <span id="diyBtClassicText"></span><br>\n',
            '                <span id="diyPinProblemsText"></span><br>\n',
            '                Tilt: <span id="diyTiltStatusText">-</span><br>\n',
            '                <i>Pin, receiver, IMU, display and radio changes take effect after Save and a reboot. Defaults come from the board profile (docs/ARCHITECTURE.md).</i></p>\n']
    for grp in GROUP_ORDER:
        html.append(f'                <h5 class="mt-3">{grp}</h5>\n')
        for name, ctype, rtk, q, d, g, l, kind, opts, h in S:
            if g != grp:
                continue
            tip = esc(h or l)
            if kind == "check":
                html.append(f'                    <div class="form-check mt-2">\n'
                            f'                        <label class="form-check-label" for="{name}">{l}</label>\n'
                            f'                        <input class="form-check-input" type="checkbox" value="" id="{name}">\n'
                            f'                        <span class="tt" data-bs-placement="right" title="{tip}"><span class="icon-info-circle text-primary ms-2"></span></span>\n'
                            f'                    </div>\n')
                continue
            html.append(f'                    <div class="form-group row">\n'
                        f'                        <label for="{name}" class="col-sm-4 col-6 col-form-label">{l}:\n'
                        f'                            <span class="tt" data-bs-placement="right" title="{tip}"><span class="icon-info-circle text-primary ms-2"></span></span>\n'
                        f'                        </label>\n')
            if kind == "select":
                o = "".join(f'<option value="{i}">{esc(t)}</option>' for i, t in enumerate(opts))
                html.append(f'                        <div class="col-sm-6 col-6"><select name="{name}" id="{name}" class="form-dropdown mb-2">{o}</select></div>\n')
            else:
                step = "0.0001" if kind == "float" else "1"
                html.append(f'                        <div class="col-sm-4 col-6"><input type="number" step="{step}" class="form-control" id="{name}"></div>\n')
            html.append('                    </div>\n')
    html.append('            </div>\n        </div>\n        </div>\n        <!-- DIY-GENERATED-END -->\n')
    p = os.path.join(fw, "AP-Config", "index.html")
    s = open(p, encoding="utf-8", newline="").read()
    a = s.find("        <!-- DIY-GENERATED-START")
    b = s.find("<!-- DIY-GENERATED-END -->")
    if a < 0:
        # First run: replace the hand-written card from the earlier version
        a = s.index("        <!-- --------- DIY Hardware")
        b = s.index("        <!-- --------- Instrument Config --------- -->")
        s = s[:a] + "".join(html) + "\n" + s[b:]
    else:
        b = s.index("\n", b) + 1
        s = s[:a] + "".join(html) + s[b:]
    write_if_changed(p, s)
    return len(S)


if __name__ == "__main__":
    print("diy settings:", generate())
