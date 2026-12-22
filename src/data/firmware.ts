// Firmware enums, settings and board profiles shared by the Studio, RTK Everywhere DIY and RTK Lite.
//   Numbers:  Firmware/libraries/DiyRtkCore/src/DiyTypes.h (values are only ever appended)
//   Labels:   tools/diy_settings.py (same option lists as Web Config > DIY Hardware)
//   Boards:   tools/boards.json -> src/data/boardPins.generated.ts (FIRMWARE_BOARDS)
// A Studio user_config.h sets DIY_PIN_<KEY> / DIY_HW_<KEY>; Board_Profiles.h turns them into the
// *_DEFAULT values of the diy* settings. RTK Lite reads no header: it is set up with AT commands.
import { FIRMWARE_BOARDS, FirmwareBoardPins } from './boardPins.generated';
import {
  AddonScreenType,
  ExternalImuId,
  ExternalLoraConfig,
  FirmwareHwConfig,
  LedFunction,
  LedItemConfig,
  SwitchFunction,
} from '../types/config';

export interface FirmwareOption {
  value: number;
  label: string;
}
export interface FirmwarePinSetting {
  key: string;
  label: string;
  group: string;
}
export interface FirmwareHwSetting {
  key: string;
  label: string;
  group: string;
  kind: 'select' | 'number' | 'float' | 'check';
  options?: FirmwareOption[];
  fallback: number | boolean;
}

const list = (labels: string[]): FirmwareOption[] => labels.map((label, value) => ({ value, label }));

// ---- Enum option lists (index = firmware value) ----
export const FW_GNSS_TYPES: FirmwareOption[] = list([
  'Auto-detect (LG290P, ZED-F9P/X20P, UM98x)',
  'Quectel LG290P / LG580P / LG680P',
  'Unicore UM980 / UM981S / UM982 / UM960',
  'u-blox ZED-F9P',
  'u-blox ZED-X20P',
  'Septentrio mosaic-X5',
  'Bynav M10/M20/M21/M22, WitMotion WTRTK-M',
  'ComNav / SinoGNSS K802/K803/K827/K9xx',
  'Allystar TAU1312 / TAU1308',
  'SkyTraq PX1122R / PX1172R(H)',
  'Quectel LC29H (DA/EA/BA)',
  'Other NMEA receiver (no configuration)',
  'Quectel LG69T (AM/AP)',
  'ST Teseo-LIV4F (DGNSS, not RTK)',
  'ICOE CM260R',
  'NavSpark NS-HP-GL / NS-HP-5',
]);
export const FW_IMU_TYPES: FirmwareOption[] = list([
  'None',
  'FMI IM19 (UART)',
  'Receiver internal tilt (UM981S)',
  'Hipnuc CH040 / HI12 / CH010 (UART)',
  'WitMotion HWT901B / WT901C (UART)',
  'BNO085 / BNO086 UART-RVC (bubble level grade)',
  'Yesense YIS130 / YIS100 (UART, experimental)',
  'ST ISM330DHCX / ASM330LHHX / LSM6DSOX (I2C)',
  'ST LSM6DSV16X (I2C)',
  'TDK ICM-42688-P (I2C)',
  'TDK ICM-20948 (I2C)',
  'BNO085 / BNO086 (I2C, SH-2)',
  'MPU-6050 / MPU-6500 / MPU-9250 (I2C)',
]);
export const FW_DISPLAY_TYPES: FirmwareOption[] = list([
  'None',
  'OLED 128x64 (SparkFun screens)',
  'OLED 64x48 (SparkFun screens)',
  'SSD1306 128x64 I2C OLED',
  'SH1106 128x64 I2C OLED (1.3 in)',
  'SSD1306 72x40 I2C OLED (0.42 in)',
  'SSD1306 128x32 I2C OLED',
  'SSD1315 128x64 OLED (keypad / encoder boards)',
  'ILI9341 240x320 SPI TFT',
  'ILI9342C 320x240 SPI TFT (M5Stack)',
  'ST7789 240x320 SPI TFT',
  'ST7789 135x240 SPI TFT (T-Display)',
  'ST7789 172x320 SPI TFT (Waveshare 1.47)',
  'ST7789 170x320 parallel TFT (T-Display-S3)',
  'ST7735S 128x160 SPI TFT',
  'E-paper 2.13 in SSD1680',
  'E-paper 1.54 in SSD1681',
  'E-paper 2.9 in SSD1680',
  'LCD 1602 I2C (PCF8574)',
  'LCD 1602 parallel 4-bit',
  'E-paper 2.13 in Heltec V1.1+',
  'ST7796 320x480 SPI TFT (3.5 in CYD)',
]);
export const FW_TOUCH_TYPES: FirmwareOption[] = list([
  'None',
  'XPT2046 resistive (SPI)',
  'FT6336 / FT5x06 capacitive (I2C 0x38)',
  'CST816 capacitive (I2C 0x15)',
  'GT911 capacitive (I2C 0x5D / 0x14)',
]);
export const FW_LORA_TYPES: FirmwareOption[] = list([
  'None',
  'SX1262 (SPI)',
  'SX1276 / SX1278 (SPI)',
  'EBYTE E22 (UART)',
  'EBYTE E32 (UART)',
  'REYAX RYLR998 / RYLR896 (UART)',
]);
export const FW_BUTTON_FUNCS: FirmwareOption[] = list([
  'None',
  'Power / sleep',
  'Menu next',
  'Menu previous',
  'Menu select',
  'Menu back',
  'Rover / Base switch',
  'Bluetooth mode switch',
  'Bluetooth pairing',
  'Firmware update (Web Config)',
  'Mark waypoint',
  'Restart tilt alignment',
  'Wi-Fi AP on/off',
  'Display backlight',
  'Restart base survey-in',
]);
export const FW_LED_FUNCS: FirmwareOption[] = list([
  'None',
  'Power / battery',
  'Bluetooth',
  'RTK fix',
  'Corrections (NTRIP / radio)',
  'Rover / Base mode',
  'Base broadcasting',
  'SD logging',
  'Wi-Fi',
  'Heartbeat',
  'Tilt',
]);
export const FW_STRIP_TYPES: FirmwareOption[] = list([
  'None',
  'WS2812B',
  'SK6812',
  'APA102',
]);
export const FW_POWER_TYPES: FirmwareOption[] = list([
  'None',
  'Heltec Vext (enable pin, low = on)',
  'Enable pin high (LilyGO PIN_POWER_ON)',
  'M5Stack CoreS3 (AXP2101 + AW9523B)',
  'M5Stack Core2 (AXP192 / AXP2101)',
  'LilyGO T-Beam Supreme (AXP2101)',
]);
export const FW_I2C_BUSES: FirmwareOption[] = list([
  'Main I2C bus',
  'Second I2C bus',
]);

// ---- Every diy* pin and board-dependent (DIY_HW_*) setting of RTK Everywhere DIY ----
export const FW_PIN_SETTINGS: FirmwarePinSetting[] = [
  { key: 'gnssTx', label: 'GNSS TX (ESP32 TX to receiver RX)', group: 'GNSS receiver' },
  { key: 'gnssRx', label: 'GNSS RX (receiver TX to ESP32 RX)', group: 'GNSS receiver' },
  { key: 'gnssReset', label: 'GNSS reset (active low)', group: 'GNSS receiver' },
  { key: 'gnssPps', label: 'GNSS PPS', group: 'GNSS receiver' },
  { key: 'i2cSda', label: 'I2C SDA (Qwiic / Grove / StemmaQT)', group: 'Buses and microSD' },
  { key: 'i2cScl', label: 'I2C SCL', group: 'Buses and microSD' },
  { key: 'i2c2Sda', label: 'Second I2C SDA (onboard display / touch / power chip)', group: 'Buses and microSD' },
  { key: 'i2c2Scl', label: 'Second I2C SCL', group: 'Buses and microSD' },
  { key: 'sdCd', label: 'microSD card detect', group: 'Buses and microSD' },
  { key: 'sdCs', label: 'microSD CS', group: 'Buses and microSD' },
  { key: 'spiSck', label: 'SPI SCK (microSD)', group: 'Buses and microSD' },
  { key: 'spiMosi', label: 'SPI MOSI (microSD)', group: 'Buses and microSD' },
  { key: 'spiMiso', label: 'SPI MISO (microSD)', group: 'Buses and microSD' },
  { key: 'powerEnable', label: 'Power enable pin (Vext / PIN_POWER_ON / I2C_POWER)', group: 'Power and battery' },
  { key: 'powerEnable2', label: 'Second power enable pin (same level)', group: 'Power and battery' },
  { key: 'batteryAdc', label: 'Battery voltage ADC', group: 'Power and battery' },
  { key: 'batteryEnable', label: 'Battery divider enable pin', group: 'Power and battery' },
  { key: 'chargerStat', label: 'Charger STAT (low = charging)', group: 'Power and battery' },
  { key: 'imuTx', label: 'IMU TX (ESP32 TX to IMU RX)', group: 'IMU and tilt' },
  { key: 'imuRx', label: 'IMU RX (IMU TX to ESP32 RX)', group: 'IMU and tilt' },
  { key: 'dispCs', label: 'Display CS (LCD 1602 parallel: EN)', group: 'Display and touch' },
  { key: 'dispDc', label: 'Display DC (LCD 1602 parallel: RS)', group: 'Display and touch' },
  { key: 'dispRst', label: 'Display reset', group: 'Display and touch' },
  { key: 'dispBusy', label: 'E-paper BUSY', group: 'Display and touch' },
  { key: 'dispBl', label: 'Backlight', group: 'Display and touch' },
  { key: 'dispSck', label: 'Display SPI SCK', group: 'Display and touch' },
  { key: 'dispMosi', label: 'Display SPI MOSI', group: 'Display and touch' },
  { key: 'dispMiso', label: 'Display SPI MISO', group: 'Display and touch' },
  { key: 'dispWr', label: 'Parallel TFT WR', group: 'Display and touch' },
  { key: 'dispRd', label: 'Parallel TFT RD', group: 'Display and touch' },
  { key: 'lcdD4', label: 'LCD 1602 parallel D4', group: 'Display and touch' },
  { key: 'lcdD5', label: 'LCD 1602 parallel D5', group: 'Display and touch' },
  { key: 'lcdD6', label: 'LCD 1602 parallel D6', group: 'Display and touch' },
  { key: 'lcdD7', label: 'LCD 1602 parallel D7', group: 'Display and touch' },
  { key: 'touchCs', label: 'Touch CS (XPT2046)', group: 'Display and touch' },
  { key: 'touchIrq', label: 'Touch IRQ', group: 'Display and touch' },
  { key: 'touchRst', label: 'Touch reset', group: 'Display and touch' },
  { key: 'touchSck', label: 'Touch SPI SCK (XPT2046, bit-banged)', group: 'Display and touch' },
  { key: 'touchMosi', label: 'Touch SPI MOSI', group: 'Display and touch' },
  { key: 'touchMiso', label: 'Touch SPI MISO', group: 'Display and touch' },
  { key: 'button', label: 'Mode button (upstream behaviour)', group: 'Buttons and LEDs' },
  { key: 'btn0', label: 'Button 1', group: 'Buttons and LEDs' },
  { key: 'btn1', label: 'Button 2', group: 'Buttons and LEDs' },
  { key: 'btn2', label: 'Button 3', group: 'Buttons and LEDs' },
  { key: 'btn3', label: 'Button 4', group: 'Buttons and LEDs' },
  { key: 'encA', label: 'Rotary encoder A (EC11)', group: 'Buttons and LEDs' },
  { key: 'encB', label: 'Rotary encoder B', group: 'Buttons and LEDs' },
  { key: 'encBtn', label: 'Rotary encoder push', group: 'Buttons and LEDs' },
  { key: 'keyR0', label: 'Keypad row 1', group: 'Buttons and LEDs' },
  { key: 'keyR1', label: 'Keypad row 2', group: 'Buttons and LEDs' },
  { key: 'keyR2', label: 'Keypad row 3', group: 'Buttons and LEDs' },
  { key: 'keyR3', label: 'Keypad row 4', group: 'Buttons and LEDs' },
  { key: 'keyC0', label: 'Keypad column 1', group: 'Buttons and LEDs' },
  { key: 'keyC1', label: 'Keypad column 2', group: 'Buttons and LEDs' },
  { key: 'keyC2', label: 'Keypad column 3', group: 'Buttons and LEDs' },
  { key: 'keyC3', label: 'Keypad column 4', group: 'Buttons and LEDs' },
  { key: 'statusLed', label: 'Status LED (Bluetooth blink)', group: 'Buttons and LEDs' },
  { key: 'led0', label: 'LED 1', group: 'Buttons and LEDs' },
  { key: 'led1', label: 'LED 2', group: 'Buttons and LEDs' },
  { key: 'led2', label: 'LED 3', group: 'Buttons and LEDs' },
  { key: 'led3', label: 'LED 4', group: 'Buttons and LEDs' },
  { key: 'beeper', label: 'Beeper / speaker (tone)', group: 'Buttons and LEDs' },
  { key: 'stripData', label: 'Strip data', group: 'Buttons and LEDs' },
  { key: 'stripClk', label: 'Strip clock (APA102)', group: 'Buttons and LEDs' },
  { key: 'loraCs', label: 'LoRa CS / NSS', group: 'LoRa corrections link' },
  { key: 'loraRst', label: 'LoRa reset', group: 'LoRa corrections link' },
  { key: 'loraDio1', label: 'LoRa DIO1 / IRQ (SX1276: DIO0)', group: 'LoRa corrections link' },
  { key: 'loraBusy', label: 'LoRa BUSY (SX1262; SX1276: DIO1)', group: 'LoRa corrections link' },
  { key: 'loraSck', label: 'LoRa SPI SCK', group: 'LoRa corrections link' },
  { key: 'loraMosi', label: 'LoRa SPI MOSI', group: 'LoRa corrections link' },
  { key: 'loraMiso', label: 'LoRa SPI MISO', group: 'LoRa corrections link' },
  { key: 'loraTx', label: 'LoRa module TX (ESP32 TX to module RX)', group: 'LoRa corrections link' },
  { key: 'loraRx', label: 'LoRa module RX (module TX to ESP32 RX)', group: 'LoRa corrections link' },
  { key: 'loraM0', label: 'EBYTE M0', group: 'LoRa corrections link' },
  { key: 'loraM1', label: 'EBYTE M1', group: 'LoRa corrections link' },
];
export const FW_HW_SETTINGS: FirmwareHwSetting[] = [
  { key: 'gnssUart', label: 'Receiver UART wired to the ESP32', group: 'GNSS receiver', kind: 'number', fallback: 1 },
  { key: 'powerType', label: 'Board power controller', group: 'Power and battery', kind: 'select', options: FW_POWER_TYPES, fallback: 0 },
  { key: 'batteryEnableActiveHigh', label: 'Battery divider enable is active high', group: 'Power and battery', kind: 'check', fallback: true },
  { key: 'batteryDividerRatio', label: 'Battery divider ratio (Vbat / Vadc)', group: 'Power and battery', kind: 'float', fallback: 2.0 },
  { key: 'displayType', label: 'Display', group: 'Display and touch', kind: 'select', options: FW_DISPLAY_TYPES, fallback: 0 },
  { key: 'displayRotation', label: 'Rotation (0-3)', group: 'Display and touch', kind: 'number', fallback: 0 },
  { key: 'displayI2cAddr', label: 'I2C address (decimal, 0 = default)', group: 'Display and touch', kind: 'number', fallback: 0 },
  { key: 'displayInvert', label: 'Invert colours (IPS TFT)', group: 'Display and touch', kind: 'check', fallback: false },
  { key: 'displayI2cBus', label: 'I2C display bus', group: 'Display and touch', kind: 'select', options: FW_I2C_BUSES, fallback: 0 },
  { key: 'dispBlActiveLow', label: 'Backlight is active low', group: 'Display and touch', kind: 'check', fallback: false },
  { key: 'touchType', label: 'Touch', group: 'Display and touch', kind: 'select', options: FW_TOUCH_TYPES, fallback: 0 },
  { key: 'touchI2cBus', label: 'Touch I2C bus', group: 'Display and touch', kind: 'select', options: FW_I2C_BUSES, fallback: 0 },
  { key: 'btnFunc0', label: 'Button 1 function', group: 'Buttons and LEDs', kind: 'select', options: FW_BUTTON_FUNCS, fallback: 0 },
  { key: 'btnFunc1', label: 'Button 2 function', group: 'Buttons and LEDs', kind: 'select', options: FW_BUTTON_FUNCS, fallback: 0 },
  { key: 'btnFunc2', label: 'Button 3 function', group: 'Buttons and LEDs', kind: 'select', options: FW_BUTTON_FUNCS, fallback: 0 },
  { key: 'btnFunc3', label: 'Button 4 function', group: 'Buttons and LEDs', kind: 'select', options: FW_BUTTON_FUNCS, fallback: 0 },
  { key: 'statusLedActiveLow', label: 'Status LED is active low', group: 'Buttons and LEDs', kind: 'check', fallback: false },
  { key: 'sdCdActiveHigh', label: 'Card detect reads HIGH with a card', group: 'Buses and microSD', kind: 'check', fallback: false },
  { key: 'ledFunc0', label: 'LED 1 function', group: 'Buttons and LEDs', kind: 'select', options: FW_LED_FUNCS, fallback: 0 },
  { key: 'ledFunc1', label: 'LED 2 function', group: 'Buttons and LEDs', kind: 'select', options: FW_LED_FUNCS, fallback: 0 },
  { key: 'ledFunc2', label: 'LED 3 function', group: 'Buttons and LEDs', kind: 'select', options: FW_LED_FUNCS, fallback: 0 },
  { key: 'ledFunc3', label: 'LED 4 function', group: 'Buttons and LEDs', kind: 'select', options: FW_LED_FUNCS, fallback: 0 },
  { key: 'ledActiveLowMask', label: 'Active-low LEDs (bit mask, LED1 = 1)', group: 'Buttons and LEDs', kind: 'number', fallback: 0 },
  { key: 'btnLatchMask', label: 'Latching switches (bit mask)', group: 'Buttons and LEDs', kind: 'number', fallback: 0 },
  { key: 'btnActiveHighMask', label: 'Buttons that read HIGH when pressed (bit mask)', group: 'Buttons and LEDs', kind: 'number', fallback: 0 },
  { key: 'btnPullDownMask', label: 'Buttons with the internal pull-down (bit mask)', group: 'Buttons and LEDs', kind: 'number', fallback: 0 },
  { key: 'btnDebounceMs', label: 'Button debounce (ms)', group: 'Buttons and LEDs', kind: 'number', fallback: 30 },
  { key: 'keypadI2cAddr', label: 'I2C keypad address (0 = GPIO keypad)', group: 'Buttons and LEDs', kind: 'number', fallback: 0 },
  { key: 'stripType', label: 'Addressable LED strip', group: 'Buttons and LEDs', kind: 'select', options: FW_STRIP_TYPES, fallback: 0 },
  { key: 'stripCount', label: 'Strip LED count', group: 'Buttons and LEDs', kind: 'number', fallback: 0 },
  { key: 'loraType', label: 'LoRa radio', group: 'LoRa corrections link', kind: 'select', options: FW_LORA_TYPES, fallback: 0 },
  { key: 'loraTcxoV', label: 'TCXO voltage (0 = crystal)', group: 'LoRa corrections link', kind: 'float', fallback: 0.0 },
];

export const FW_HEADING_SOURCES: FirmwareOption[] = list(['Auto', 'GNSS motion (rock the pole or walk)', 'Dual-antenna receiver only']);

export const optionLabel = (options: FirmwareOption[], value: number | boolean | undefined): string =>
  options.find((o) => o.value === Number(value ?? 0))?.label ?? `#${value}`;

// ---- Display kinds (which pins a display uses, which simulator screen shows it) ----
export type FirmwareDisplayKind = 'none' | 'oled_i2c' | 'tft_spi' | 'tft_parallel' | 'epaper_spi' | 'lcd_i2c' | 'lcd_parallel';
export const FW_DISPLAY_KIND: FirmwareDisplayKind[] = [
  'none',
  'oled_i2c', 'oled_i2c', 'oled_i2c', 'oled_i2c', 'oled_i2c', 'oled_i2c', 'oled_i2c',
  'tft_spi', 'tft_spi', 'tft_spi', 'tft_spi', 'tft_spi', 'tft_parallel', 'tft_spi',
  'epaper_spi', 'epaper_spi', 'epaper_spi',
  'lcd_i2c', 'lcd_parallel',
  'epaper_spi',
];

// ---- Studio choices -> firmware numbers ----
// Button functions: same order as the Studio's SwitchFunction list (DIY_BUTTON_FUNC_e)
export const SWITCH_FUNCTION_TO_FW: Record<SwitchFunction, number> = {
  power_sleep: 1,
  menu_next: 2,
  menu_prev: 3,
  menu_select: 4,
  menu_back: 5,
  gnss_mode_switch: 6,
  comms_mode_switch: 7,
  bt_pairing: 8,
  firmware_update_mode: 9,
  mark_waypoint: 10,
  zero_tilt_imu: 11,
  toggle_wifi_ap: 12,
  display_backlight: 13,
  base_restart_survey: 14,
};

// LED functions (DIY_LED_FUNC_e). 'custom' is the firmware heartbeat pattern.
export const LED_FUNCTION_TO_FW: Record<LedFunction, number> = {
  power_battery: 1,
  bt_status: 2,
  rtk_fix_status: 3,
  ntrip_corr_status: 4,
  gnss_mode: 5,
  base_caster_status: 6,
  sd_logging: 7,
  wifi_status: 8,
  custom: 9,
  tilt_status: 10,
};

export const STRIP_PROTOCOL_TO_FW: Record<NonNullable<LedItemConfig['stripProtocol']>, number> = {
  ws2812b: 1,
  sk6812: 2,
  apa102: 3,
};

export const LORA_CHIP_TO_FW: Record<ExternalLoraConfig['chip'], number> = {
  sx1262: 1,
  sx1276_sx1278: 2,
  ebyte_e22_uart: 3,
  ebyte_e32_uart: 4,
  reyax_rylr998_uart: 5,
};

// Add-on screen card -> default firmware display type (changeable in Firmware Hardware > Display)
export const ADDON_SCREEN_TO_FW: Record<AddonScreenType, number> = {
  none: 0,
  lcd1602_i2c: 18,
  lcd1602_parallel: 19,
  ssd1306_096_i2c: 3,
  sh1106_13_i2c: 4,
  ssd1315_keypad_i2c: 7,
  oled_ec11_combo: 7,
  st7735s_18_spi: 14,
  st7789_24_spi: 10,
  tft_ec11_combo: 14,
  eink_ssd1680: 17,
};

// External tilt IMUs (DIY_IMU_TYPE_e). 2 (receiver internal tilt) is chosen from the GNSS card.
export const IMU_ID_TO_FW: Record<ExternalImuId, number> = {
  none: 0,
  im19: 1,
  hipnuc: 3,
  witmotion: 4,
  bno085: 5,
  yesense: 6,
  ism330dhcx: 7,
  lsm6dsv16x: 8,
  icm42688: 9,
  icm20948: 10,
  bno085_i2c: 11,
  mpu6050: 12,
};
export const FW_IMU_INTERNAL = 2;

export const EXTERNAL_IMU_OPTIONS: { id: ExternalImuId; label: string; note?: string }[] = [
  { id: 'none', label: 'No IMU' },
  { id: 'im19', label: 'FMI IM19 (UART)', note: '$199.95; RTK Everywhere only' },
  { id: 'hipnuc', label: 'Hipnuc CH040 / HI12 / CH010 (UART)', note: 'quote needed' },
  { id: 'witmotion', label: 'WitMotion HWT901B / WT901C (UART)', note: '~$62' },
  { id: 'bno085', label: 'BNO085 / BNO086 UART-RVC', note: 'bubble level grade' },
  { id: 'yesense', label: 'Yesense YIS130 / YIS100 (UART)', note: 'experimental' },
  { id: 'ism330dhcx', label: 'ST ISM330DHCX / ASM330LHHX / LSM6DSOX (I2C)', note: 'Adafruit 4502 $19.95' },
  { id: 'lsm6dsv16x', label: 'ST LSM6DSV16X (I2C)' },
  { id: 'icm42688', label: 'TDK ICM-42688-P (I2C)' },
  { id: 'icm20948', label: 'TDK ICM-20948 (I2C)' },
  { id: 'bno085_i2c', label: 'BNO085 / BNO086 (I2C, SH-2)' },
  { id: 'mpu6050', label: 'MPU-6050 / MPU-6500 / MPU-9250 (I2C)' },
];

// ---- Board profiles ----
export type FirmwareTier = FirmwareBoardPins['tier'];
export const FIRMWARE_TIER_LABEL: Record<FirmwareTier, string> = {
  full: 'RTK Everywhere (full)',
  lite: 'RTK Lite',
};

/** Firmware board profile for a Studio board id (or a firmware id). */
export function getFirmwareBoard(boardId: string): FirmwareBoardPins | undefined {
  return FIRMWARE_BOARDS.find((b) => b.id === boardId) ?? FIRMWARE_BOARDS.find((b) => b.studioIds.includes(boardId));
}

/** Board defaults for the firmware DIY Hardware settings (copied, so edits do not touch FIRMWARE_BOARDS). */
export function firmwareHwDefaults(boardId: string): FirmwareHwConfig {
  const fw = getFirmwareBoard(boardId);
  return { boardId: fw?.id ?? boardId, pins: { ...(fw?.pins ?? {}) }, hw: { ...(fw?.hw ?? {}) } };
}

/** Value of a DIY_HW_* setting: Studio choice, else board profile, else the firmware fallback. */
export function hwValue(fwHw: FirmwareHwConfig | undefined, key: string): number | boolean {
  const v = fwHw?.hw[key];
  if (v !== undefined) return v;
  const fw = fwHw ? getFirmwareBoard(fwHw.boardId) : undefined;
  if (fw && fw.hw[key] !== undefined) return fw.hw[key];
  return FW_HW_SETTINGS.find((s) => s.key === key)?.fallback ?? 0;
}

/** gnssTx -> GNSS_TX, i2c2Sda -> I2C2_SDA, btnFunc0 -> BTN_FUNC0, loraTcxoV -> LORA_TCXO_V */
export const macroKey = (key: string): string => key.replace(/([a-z0-9])([A-Z])/g, '$1_$2').toUpperCase();

// ---- Building and flashing ----
export type FlashMethod = 'esptool' | 'uf2' | 'uf2_dfu';
export function flashMethodForChip(chip: string): FlashMethod {
  if (chip.startsWith('esp32')) return 'esptool';
  if (chip === 'nrf52840') return 'uf2_dfu';
  return 'uf2'; // rp2040, rp2350
}

/** Command that builds the board's firmware (tools/build.sh for RTK Everywhere, tools/build_lite.sh for RTK Lite). */
export function buildCommandFor(fw: FirmwareBoardPins): string {
  return fw.tier === 'lite' ? `tools/build_lite.sh ${fw.target}` : `tools/build.sh ${fw.target}`;
}

/** Output folder and file names written by the build scripts (and attached to releases); * = version. */
export function firmwareArtifacts(fw: FirmwareBoardPins): { folder: string; files: string[] } {
  if (fw.tier === 'full')
    return {
      folder: `build/${fw.target}/`,
      files: [
        `RTK_Everywhere_DIY_${fw.target}_v*_merged_flash_at_0x0.bin`,
        `RTK_Everywhere_DIY_${fw.target}_v*.bin (OTA / Web Config upload)`,
      ],
    };
  const base = `RTK_Lite_${fw.target}_v*`;
  const method = flashMethodForChip(fw.chip);
  return {
    folder: `build/lite/${fw.target}/`,
    files:
      method === 'esptool'
        ? [`${base}_merged_flash_at_0x0.bin`, `${base}.bin`]
        : method === 'uf2'
        ? [`${base}.uf2`]
        : [`${base}.uf2`, `${base}.zip (adafruit-nrfutil / BLE DFU)`, `${base}.hex`],
  };
}

/** esptool --chip name and the address of the second-stage bootloader. */
export function esptoolChip(chip: string): { name: string; bootloader: string } {
  return { name: chip, bootloader: chip === 'esp32' ? '0x1000' : '0x0' };
}

// ---- RTK Lite AT setting names (Firmware/RTK_Lite/LiteSettings.cpp) for the DIY pin keys ----
export const LITE_AT_PIN_NAMES: Record<string, string> = {
  gnssTx: 'PinGnssTx',
  gnssRx: 'PinGnssRx',
  gnssReset: 'PinGnssReset',
  gnssPps: 'PinGnssPps',
  powerEnable: 'PinPowerEnable',
  i2cSda: 'PinI2cSda',
  i2cScl: 'PinI2cScl',
  imuTx: 'PinImuTx',
  imuRx: 'PinImuRx',
  spiSck: 'PinSpiSck',
  spiMosi: 'PinSpiMosi',
  spiMiso: 'PinSpiMiso',
  loraCs: 'PinLoraCs',
  loraDio1: 'PinLoraDio1',
  loraRst: 'PinLoraRst',
  loraBusy: 'PinLoraBusy',
  loraTx: 'PinLoraTx',
  loraRx: 'PinLoraRx',
  loraM0: 'PinLoraM0',
  loraM1: 'PinLoraM1',
  dispCs: 'PinDisplayCs',
  dispDc: 'PinDisplayDc',
  dispRst: 'PinDisplayRst',
  dispBusy: 'PinDisplayBusy',
  dispBl: 'PinDisplayBacklight',
  dispSck: 'PinDisplaySck',
  dispMosi: 'PinDisplayMosi',
  sdCs: 'PinSdCs',
  button: 'PinButton',
  button2: 'PinButton2',
  statusLed: 'PinStatusLed',
  rgbLed: 'PinNeoPixel',
  batteryAdc: 'PinBatteryAdc',
  chargerStat: 'PinChargerStat',
};

// ---- Which firmware pins the Studio editors own ----
// Core pins (PinMatrixEditor / config.pins), buttons (SwitchesLedsEditor), LEDs and the strip are edited
// in the Studio and written to user_config.h from there. Every other pin of the board profile (display,
// touch, LoRa radio, SPI, power, battery, IMU UART, mode button) is board hardware the allocator avoids.
const MANAGED_FULL = [
  'gnssTx', 'gnssRx', 'gnssReset', 'gnssPps', 'i2cSda', 'i2cScl', 'statusLed', 'sdCs', 'loraCs',
  'btn0', 'btn1', 'btn2', 'btn3', 'led0', 'led1', 'led2', 'led3', 'stripData', 'stripClk',
];
const MANAGED_LITE = [...MANAGED_FULL, 'button', 'button2', 'rgbLed'];
export const managedPinKeys = (tier: FirmwareTier): Set<string> => new Set(tier === 'lite' ? MANAGED_LITE : MANAGED_FULL);

/** Effective firmware pin map of the board: Studio firmware edits if they belong to this board, else the profile. */
export function boardFirmwarePins(boardId: string, fwHw?: FirmwareHwConfig): Record<string, number> {
  const fw = getFirmwareBoard(boardId);
  if (!fw) return {};
  return fwHw && fwHw.boardId === fw.id ? { ...fw.pins, ...fwHw.pins } : { ...fw.pins };
}

/** Board hardware pins (not owned by a Studio editor) with their setting labels. */
export function fixedFirmwarePins(boardId: string, fwHw?: FirmwareHwConfig): { key: string; pin: number; label: string }[] {
  const fw = getFirmwareBoard(boardId);
  if (!fw) return [];
  const managed = managedPinKeys(fw.tier);
  return Object.entries(boardFirmwarePins(boardId, fwHw))
    .filter(([k, v]) => v >= 0 && !managed.has(k))
    .map(([key, pin]) => ({ key, pin, label: FW_PIN_SETTINGS.find((s) => s.key === key)?.label ?? key }));
}
