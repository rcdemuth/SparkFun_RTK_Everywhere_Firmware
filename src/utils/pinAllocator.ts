import { BoardDefinition, ChipFamily, LedItemConfig, SwitchItemConfig, SystemConfiguration } from '../types/config';
import { fixedFirmwarePins } from '../data/firmware';

/**
 * GPIO Architecture Database & Pin Allocation Engine
 * Actively prevents pin collisions between GNSS, I2C, SPI, Displays, SD, LoRa, Switches, and LEDs.
 * Enforces hardware constraints:
 * - ESP32: GPIO 34, 35, 36, 39 are INPUT-ONLY (no internal pullup, cannot drive LEDs/outputs).
 * - ESP32: GPIO 6-11 are connected to integrated SPI flash (strictly forbidden).
 * - ESP32-S3: GPIO 26-37 reserved for Octal Flash / PSRAM on most dual-core modules.
 * - ESP32-C3: GPIO 11-17 reserved for flash; GPIO 0-10, 18-21 safe.
 * - ESP32-C6: GPIO 0-23 safe.
 * - RP2040: GPIO 0-29 safe.
 */

// Forbidden SPI Flash / PSRAM pins per architecture
export const FORBIDDEN_FLASH_PINS: Record<ChipFamily, number[]> = {
  esp32: [6, 7, 8, 9, 10, 11],
  'esp32-s3': [26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37],
  'esp32-c3': [11, 12, 13, 14, 15, 16, 17],
  'esp32-c6': [24, 25, 26, 27, 28, 29, 30, 31],
  rp2040: [],
  rp2350: [],
  nrf52840: [],
};

// Input-only GPIOs (cannot drive LEDs or output signals)
export const INPUT_ONLY_PINS: Record<ChipFamily, number[]> = {
  esp32: [34, 35, 36, 39],
  'esp32-s3': [],
  'esp32-c3': [],
  'esp32-c6': [],
  rp2040: [],
  rp2350: [],
  nrf52840: [],
};

// Strapping pins that affect boot mode
export const STRAPPING_PINS: Record<ChipFamily, number[]> = {
  esp32: [0, 2, 12, 15],
  'esp32-s3': [0, 3, 45, 46],
  'esp32-c3': [2, 8, 9],
  'esp32-c6': [8, 9, 15],
  rp2040: [],
  rp2350: [],
  nrf52840: [],
};

// Recommended safe GPIO pools per architecture
export const SAFE_GPIO_POOLS: Record<ChipFamily, { outputs: number[]; inputs: number[] }> = {
  esp32: {
    outputs: [21, 22, 25, 26, 27, 4, 13, 14, 16, 17, 18, 19, 23, 32, 33, 2, 12, 15],
    inputs: [34, 35, 36, 39, 32, 33, 25, 26, 27, 13, 14, 16, 17, 21, 22, 0, 4],
  },
  'esp32-s3': {
    outputs: [1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 17, 18, 21, 38, 39, 40, 41, 42, 43, 44, 47, 48],
    inputs: [1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 17, 18, 21, 38, 39, 40, 41, 42, 43, 44, 47, 48, 0],
  },
  'esp32-c3': {
    outputs: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 18, 19, 20, 21],
    inputs: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 18, 19, 20, 21],
  },
  'esp32-c6': {
    outputs: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17, 18, 19, 20, 21, 22, 23],
    inputs: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17, 18, 19, 20, 21, 22, 23],
  },
  rp2040: {
    outputs: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 26, 27, 28],
    inputs: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 26, 27, 28],
  },
  rp2350: {
    outputs: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 26, 27, 28],
    inputs: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 26, 27, 28],
  },
  nrf52840: {
    outputs: [2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31],
    inputs: [2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31],
  },
};

export interface PinUsageDetail {
  pin: number;
  name: string;
  source: 'board_hardware' | 'gnss' | 'i2c' | 'spi' | 'screen' | 'sd' | 'lora' | 'switch' | 'led';
  direction: 'in' | 'out' | 'inout';
  critical: boolean;
}

/**
 * Checks whether a pin is strictly input-only on the target chip.
 */
export function isInputOnlyPin(family: ChipFamily, pin: number): boolean {
  return (INPUT_ONLY_PINS[family] || []).includes(pin);
}

/**
 * Checks whether a pin is reserved for flash/PSRAM on the target chip.
 */
export function isForbiddenFlashPin(family: ChipFamily, pin: number): boolean {
  return (FORBIDDEN_FLASH_PINS[family] || []).includes(pin);
}

/**
 * Returns all pins currently used across the entire system configuration.
 */
export function getAllUsedPinsDetailed(
  config: SystemConfiguration,
  board: BoardDefinition
): Map<number, PinUsageDetail[]> {
  const map = new Map<number, PinUsageDetail[]>();

  const registerPin = (
    pin: number | undefined,
    name: string,
    source: PinUsageDetail['source'],
    direction: PinUsageDetail['direction'],
    critical: boolean = false
  ) => {
    if (pin === undefined || pin === null || pin < 0) return;
    const existing = map.get(pin) || [];
    existing.push({ pin, name, source, direction, critical });
    map.set(pin, existing);
  };

  // 1. Onboard fixed hardware pins (cannot be relocated)
  const dPins = board.defaultPins;
  if (board.hasDisplay) {
    registerPin(dPins.displayCs, `${board.name} Display CS`, 'board_hardware', 'out', true);
    registerPin(dPins.displayDc, `${board.name} Display DC`, 'board_hardware', 'out', true);
    registerPin(dPins.displayRst, `${board.name} Display RST`, 'board_hardware', 'out', true);
    registerPin(dPins.touchCs, `${board.name} Touch CS`, 'board_hardware', 'out', true);
    registerPin(dPins.touchIrq, `${board.name} Touch IRQ`, 'board_hardware', 'in', true);
  }
  if (board.hasMicroSD) {
    registerPin(dPins.sdCs, `${board.name} Onboard SD CS`, 'board_hardware', 'out', true);
    registerPin(dPins.spiMosi, `${board.name} SPI MOSI`, 'board_hardware', 'out', true);
    registerPin(dPins.spiMiso, `${board.name} SPI MISO`, 'board_hardware', 'in', true);
    registerPin(dPins.spiSclk, `${board.name} SPI SCK`, 'board_hardware', 'out', true);
  }
  if (board.batteryAdcPin !== undefined && board.batteryAdcPin >= 0) {
    registerPin(board.batteryAdcPin, `${board.name} Battery ADC`, 'board_hardware', 'in', true);
  }
  // (an onboard button pre-filled into the switch list from the board profile is that switch)
  if (dPins.btnUser !== undefined && dPins.btnUser >= 0 && !(config.switches || []).some((sw) => sw.gpio1 === dPins.btnUser)) {
    registerPin(dPins.btnUser, `${board.name} User Button`, 'board_hardware', 'in', false);
  }
  // Firmware board profile (tools/boards.json): display, touch, LoRa, SPI, power, battery, IMU UART...
  fixedFirmwarePins(board.id, config.firmwareHw).forEach(({ pin, label }) => {
    if ((map.get(pin) || []).some((u) => u.source === 'board_hardware')) return; // shared bus, already listed
    registerPin(pin, `${board.name} ${label}`, 'board_hardware', 'inout', true);
  });

  // 2. GNSS & Core Buses
  registerPin(config.pins.gnssTx, 'GNSS UART TX (MCU Out)', 'gnss', 'out', true);
  registerPin(config.pins.gnssRx, 'GNSS UART RX (MCU In)', 'gnss', 'in', true);
  registerPin(config.pins.gnssReset, 'GNSS Hardware Reset', 'gnss', 'out');
  registerPin(config.pins.gnssPps, 'GNSS PPS Interrupt', 'gnss', 'in');

  registerPin(config.pins.i2cSda, 'I2C Bus SDA', 'i2c', 'inout', true);
  registerPin(config.pins.i2cScl, 'I2C Bus SCL', 'i2c', 'out', true);

  registerPin(config.pins.statusLed, 'System Status LED', 'led', 'out');
  registerPin(config.pins.sdCs, 'MicroSD Chip Select', 'sd', 'out');
  registerPin(config.pins.loraCs, 'LoRa Radio CS', 'lora', 'out');

  // 3. Add-on Screen
  const sc = config.addons?.screen;
  if (sc && sc.enabled) {
    if (sc.type === 'lcd1602_parallel') {
      registerPin(sc.pins.lcdRs, 'LCD 1602 RS', 'screen', 'out');
      registerPin(sc.pins.lcdEn, 'LCD 1602 EN', 'screen', 'out');
      registerPin(sc.pins.lcdD4, 'LCD 1602 D4', 'screen', 'out');
      registerPin(sc.pins.lcdD5, 'LCD 1602 D5', 'screen', 'out');
      registerPin(sc.pins.lcdD6, 'LCD 1602 D6', 'screen', 'out');
      registerPin(sc.pins.lcdD7, 'LCD 1602 D7', 'screen', 'out');
    } else if (sc.type.includes('spi') || sc.type.includes('eink')) {
      registerPin(sc.pins.cs, 'Addon Screen CS', 'screen', 'out');
      registerPin(sc.pins.dc, 'Addon Screen DC', 'screen', 'out');
      registerPin(sc.pins.rst, 'Addon Screen RST', 'screen', 'out');
      registerPin(sc.pins.blk, 'Addon Screen Backlight', 'screen', 'out');
      registerPin(sc.pins.busy, 'Addon Screen Busy', 'screen', 'in');
    }
    if (sc.type.includes('combo')) {
      registerPin(sc.pins.ec11A, 'Rotary EC11 Channel A', 'screen', 'in');
      registerPin(sc.pins.ec11B, 'Rotary EC11 Channel B', 'screen', 'in');
      registerPin(sc.pins.ec11Btn, 'Rotary EC11 Button', 'screen', 'in');
    }
  }

  // 4. Add-on MicroSD
  const sd = config.addons?.sd;
  if (sd && sd.enabled) {
    registerPin(sd.pins.cs, 'Addon SD CS', 'sd', 'out');
    registerPin(sd.pins.cd, 'Addon SD Card Detect', 'sd', 'in');
  }

  // 5. Add-on LoRa
  const lora = config.addons?.lora;
  if (lora && lora.enabled) {
    if (lora.chip.includes('uart')) {
      registerPin(lora.pins.tx, 'LoRa UART TX', 'lora', 'out');
      registerPin(lora.pins.rx, 'LoRa UART RX', 'lora', 'in');
      registerPin(lora.pins.aux, 'LoRa AUX Line', 'lora', 'in');
    } else {
      registerPin(lora.pins.cs, 'LoRa SPI CS', 'lora', 'out');
      registerPin(lora.pins.rst, 'LoRa Reset', 'lora', 'out');
      registerPin(lora.pins.dio1, 'LoRa DIO1', 'lora', 'in');
      registerPin(lora.pins.busy, 'LoRa Busy', 'lora', 'in');
    }
  }

  // 6. User Switches
  if (config.switches && config.switches.length > 0) {
    config.switches.forEach((sw) => {
      registerPin(sw.gpio1, `Switch: ${sw.label} (Pole 1)`, 'switch', 'in');
      registerPin(sw.gpio2, `Switch: ${sw.label} (Throw 2)`, 'switch', 'in');
      registerPin(sw.gpio3, `Switch: ${sw.label} (Pole 2)`, 'switch', 'in');
      registerPin(sw.gpio4, `Switch: ${sw.label} (Pole 2 Throw 2)`, 'switch', 'in');
    });
  }

  // 7. Status LEDs
  if (config.leds && config.leds.length > 0) {
    config.leds.forEach((led) => {
      if (led.type === 'rgb_discrete' && led.rgbPins) {
        registerPin(led.rgbPins.r, `LED: ${led.label} (Red)`, 'led', 'out');
        registerPin(led.rgbPins.g, `LED: ${led.label} (Green)`, 'led', 'out');
        registerPin(led.rgbPins.b, `LED: ${led.label} (Blue)`, 'led', 'out');
      } else {
        registerPin(led.pin, `LED: ${led.label}`, 'led', 'out');
      }
    });
  }

  return map;
}

/**
 * Returns a simple set of all currently used GPIO numbers.
 */
export function getAllUsedPinsSet(config: SystemConfiguration, board: BoardDefinition): Set<number> {
  const map = getAllUsedPinsDetailed(config, board);
  return new Set(map.keys());
}

/**
 * Finds the next safe, unused GPIO pin for the target architecture.
 * If forOutput is true, guarantees the pin is capable of driving outputs (avoiding ESP32 34-39).
 */
export function allocateNextFreePin(
  usedPins: Set<number>,
  family: ChipFamily,
  forOutput: boolean,
  preferredCandidate?: number
): number {
  const pool = SAFE_GPIO_POOLS[family] || SAFE_GPIO_POOLS.esp32;
  const candidateList = forOutput ? pool.outputs : pool.inputs;
  const forbidden = FORBIDDEN_FLASH_PINS[family] || [];
  const inputOnly = INPUT_ONLY_PINS[family] || [];

  // 1. Try preferred candidate if safe & free
  if (
    preferredCandidate !== undefined &&
    preferredCandidate >= 0 &&
    !usedPins.has(preferredCandidate) &&
    !forbidden.includes(preferredCandidate) &&
    (!forOutput || !inputOnly.includes(preferredCandidate))
  ) {
    return preferredCandidate;
  }

  // 2. Iterate through architecture candidate pool
  for (const pin of candidateList) {
    if (
      !usedPins.has(pin) &&
      !forbidden.includes(pin) &&
      (!forOutput || !inputOnly.includes(pin))
    ) {
      return pin;
    }
  }

  // 3. Fallback search across integer range (0 to 39 for ESP32, 0 to 48 for S3, 0 to 29 for RP2040)
  const maxPin = family === 'esp32-s3' ? 48 : family === 'rp2040' ? 29 : family === 'esp32-c3' ? 21 : 33;
  // GPIO numbers the chip does not have
  const missing = family === 'esp32' ? [20, 24, 28, 29, 30, 31] : family === 'esp32-s3' ? [22, 23, 24, 25] : [];
  for (let pin = 0; pin <= maxPin; pin++) {
    if (
      !missing.includes(pin) &&
      !usedPins.has(pin) &&
      !forbidden.includes(pin) &&
      (!forOutput || !inputOnly.includes(pin))
    ) {
      return pin;
    }
  }

  return -1;
}

export interface PinValidationIssue {
  type: 'collision' | 'input_only_for_output' | 'flash_conflict' | 'strapping_warning' | 'uart_i2c_clash';
  severity: 'error' | 'warning';
  pin: number;
  message: string;
  involved: string[];
}

/**
 * Validates the full system configuration and reports any GPIO issues.
 */
export function validateFullPinConfiguration(
  config: SystemConfiguration,
  board: BoardDefinition
): PinValidationIssue[] {
  const issues: PinValidationIssue[] = [];
  const usedPins = getAllUsedPinsDetailed(config, board);
  const family = board.family;
  const inputOnly = INPUT_ONLY_PINS[family] || [];
  const forbidden = FORBIDDEN_FLASH_PINS[family] || [];
  const strapping = STRAPPING_PINS[family] || [];

  usedPins.forEach((usages, pin) => {
    const names = usages.map((u) => u.name);

    // 1. Check direct collision (more than 1 peripheral on the pin)
    // Note: Multiple I2C devices sharing the same SDA/SCL is fine, but UART/SPI/LEDs sharing is not!
    if (usages.length > 1) {
      const isPureI2cShare = usages.every((u) => u.source === 'i2c');
      const isBoardShare = usages.every((u) => u.source === 'board_hardware'); // e.g. LCD + SD on one SPI bus
      if (!isPureI2cShare && !isBoardShare) {
        issues.push({
          type: 'collision',
          severity: 'error',
          pin,
          message: `GPIO ${pin} is assigned to multiple incompatible components: ${names.join(' AND ')}.`,
          involved: names,
        });
      }
    }

    // 2. Check forbidden flash pins
    if (forbidden.includes(pin)) {
      issues.push({
        type: 'flash_conflict',
        severity: 'error',
        pin,
        message: `GPIO ${pin} (${names.join(', ')}) is wired to internal SPI Flash/PSRAM! Using this will cause boot loops or crashes.`,
        involved: names,
      });
    }

    // 3. Check input-only pins used as outputs (e.g. for LEDs)
    if (inputOnly.includes(pin)) {
      const outputUsages = usages.filter((u) => u.direction === 'out' || u.source === 'led');
      if (outputUsages.length > 0) {
        const outNames = outputUsages.map((u) => u.name).join(', ');
        issues.push({
          type: 'input_only_for_output',
          severity: 'error',
          pin,
          message: `GPIO ${pin} on ${family.toUpperCase()} is physically INPUT-ONLY. Cannot drive ${outNames}!`,
          involved: outNames.split(', '),
        });
      }
    }

    // 4. Strapping pin warnings
    if (strapping.includes(pin)) {
      issues.push({
        type: 'strapping_warning',
        severity: 'warning',
        pin,
        message: `GPIO ${pin} (${names.join(', ')}) is a boot strapping pin. Ensure pull-up/down resistors do not prevent boot.`,
        involved: names,
      });
    }
  });

  // 5. Dedicated UART vs I2C clash check
  const uartPins = [
    config.pins.gnssTx,
    config.pins.gnssRx,
    config.addons?.lora?.enabled && config.addons.lora.chip.includes('uart') ? config.addons.lora.pins.tx : -1,
    config.addons?.lora?.enabled && config.addons.lora.chip.includes('uart') ? config.addons.lora.pins.rx : -1,
  ].filter((p) => p >= 0);

  const i2cPins = [config.pins.i2cSda, config.pins.i2cScl].filter((p) => p >= 0);
  uartPins.forEach((uPin) => {
    if (i2cPins.includes(uPin)) {
      issues.push({
        type: 'uart_i2c_clash',
        severity: 'error',
        pin: uPin,
        message: `GPIO ${uPin} is simultaneously assigned to both UART and I2C buses. These must be isolated.`,
        involved: ['UART Bus', 'I2C Bus'],
      });
    }
  });

  return issues;
}

/**
 * Smart Auto-Resolver:
 * Automatically reorganizes all peripherals, accessories, switches, and LEDs
 * so that they strictly avoid pins used by onboard hardware and other accessories.
 */
export function resolveAllPinConflicts(
  config: SystemConfiguration,
  board: BoardDefinition
): SystemConfiguration {
  const family = board.family;
  const assigned = new Set<number>();

  // 1. Lock in onboard PCB hardware pins (these are physically non-negotiable)
  const dPins = board.defaultPins;
  if (board.hasDisplay) {
    if (dPins.displayCs !== undefined && dPins.displayCs >= 0) assigned.add(dPins.displayCs);
    if (dPins.displayDc !== undefined && dPins.displayDc >= 0) assigned.add(dPins.displayDc);
    if (dPins.displayRst !== undefined && dPins.displayRst >= 0) assigned.add(dPins.displayRst);
    if (dPins.touchCs !== undefined && dPins.touchCs >= 0) assigned.add(dPins.touchCs);
    if (dPins.touchIrq !== undefined && dPins.touchIrq >= 0) assigned.add(dPins.touchIrq);
  }
  if (board.hasMicroSD) {
    if (dPins.sdCs !== undefined && dPins.sdCs >= 0) assigned.add(dPins.sdCs);
    if (dPins.spiMosi !== undefined && dPins.spiMosi >= 0) assigned.add(dPins.spiMosi);
    if (dPins.spiMiso !== undefined && dPins.spiMiso >= 0) assigned.add(dPins.spiMiso);
    if (dPins.spiSclk !== undefined && dPins.spiSclk >= 0) assigned.add(dPins.spiSclk);
  }
  if (board.batteryAdcPin !== undefined && board.batteryAdcPin >= 0) {
    assigned.add(board.batteryAdcPin);
  }
  // Pins of the firmware board profile that no Studio editor owns (display, touch, LoRa radio, power...)
  fixedFirmwarePins(board.id, config.firmwareHw).forEach(({ pin }) => assigned.add(pin));

  // 2. GNSS UART TX and RX (Primary mission-critical bus)
  let newGnssTx = config.pins.gnssTx;
  if (newGnssTx < 0 || assigned.has(newGnssTx) || isInputOnlyPin(family, newGnssTx)) {
    newGnssTx = allocateNextFreePin(assigned, family, true, dPins.gnssTx);
  }
  assigned.add(newGnssTx);

  let newGnssRx = config.pins.gnssRx;
  if (newGnssRx < 0 || assigned.has(newGnssRx)) {
    newGnssRx = allocateNextFreePin(assigned, family, false, dPins.gnssRx);
  }
  assigned.add(newGnssRx);

  // 3. I2C Bus SDA and SCL (Must be separate from UART!)
  let newSda = config.pins.i2cSda;
  let newScl = config.pins.i2cScl;
  // -1 / -1 on a board whose profile has no I2C bus (e.g. CYD: GPIO25/26 are touch and speaker) stays off
  const noI2cBus = newSda < 0 && newScl < 0 && (dPins.i2cSda ?? -1) < 0;
  if (noI2cBus) {
    // keep -1
  } else if (
    newSda < 0 ||
    newSda === newGnssTx ||
    newSda === newGnssRx ||
    assigned.has(newSda) ||
    isInputOnlyPin(family, newSda)
  ) {
    newSda = allocateNextFreePin(assigned, family, true, dPins.i2cSda);
    assigned.add(newSda);
  } else {
    assigned.add(newSda);
  }

  if (noI2cBus) {
    // keep -1
  } else if (
    newScl < 0 ||
    newScl === newGnssTx ||
    newScl === newGnssRx ||
    newScl === newSda ||
    assigned.has(newScl) ||
    isInputOnlyPin(family, newScl)
  ) {
    newScl = allocateNextFreePin(assigned, family, true, dPins.i2cScl);
    assigned.add(newScl);
  } else {
    assigned.add(newScl);
  }

  // GNSS reset stays where it is, but nothing else may be moved onto it
  if (config.pins.gnssReset >= 0) assigned.add(config.pins.gnssReset);

  // 4. GNSS PPS interrupt (Can safely use input-only pins like 35 or 34 on ESP32!)
  let newPps = config.pins.gnssPps;
  if (newPps >= 0 && assigned.has(newPps)) {
    newPps = allocateNextFreePin(assigned, family, false, family === 'esp32' ? 35 : dPins.gnssPps);
  }
  if (newPps >= 0) assigned.add(newPps);

  // 5. System Status LED (Must be output capable, not input-only)
  let newStatusLed = config.pins.statusLed;
  if (newStatusLed >= 0 && (assigned.has(newStatusLed) || isInputOnlyPin(family, newStatusLed))) {
    newStatusLed = allocateNextFreePin(assigned, family, true, dPins.ledStatus);
  }
  if (newStatusLed >= 0) assigned.add(newStatusLed);

  // 6. MicroSD & LoRa CS
  let newSdCs = config.pins.sdCs;
  const isBoardSlotCs = board.hasMicroSD && newSdCs === dPins.sdCs; // the onboard slot's own CS
  if (newSdCs >= 0 && !isBoardSlotCs && (assigned.has(newSdCs) || isInputOnlyPin(family, newSdCs))) {
    newSdCs = allocateNextFreePin(assigned, family, true, dPins.sdCs);
  }
  if (newSdCs >= 0) assigned.add(newSdCs);

  let newLoraCs = config.pins.loraCs;
  if (newLoraCs >= 0 && (assigned.has(newLoraCs) || isInputOnlyPin(family, newLoraCs))) {
    newLoraCs = allocateNextFreePin(assigned, family, true, dPins.loraCs);
  }
  if (newLoraCs >= 0) assigned.add(newLoraCs);

  // 7. Addon Screen Pins
  const updatedScreen = { ...config.addons.screen, pins: { ...config.addons.screen.pins } };
  if (updatedScreen.enabled) {
    if (updatedScreen.type === 'lcd1602_parallel') {
      const keys: (keyof typeof updatedScreen.pins)[] = ['lcdRs', 'lcdEn', 'lcdD4', 'lcdD5', 'lcdD6', 'lcdD7'];
      keys.forEach((k) => {
        let p = updatedScreen.pins[k];
        if (p === undefined || p < 0 || assigned.has(p) || isInputOnlyPin(family, p)) {
          p = allocateNextFreePin(assigned, family, true);
          updatedScreen.pins[k] = p;
        }
        if (p >= 0) assigned.add(p);
      });
    } else if (updatedScreen.type.includes('spi') || updatedScreen.type.includes('eink')) {
      const outKeys: (keyof typeof updatedScreen.pins)[] = ['cs', 'dc', 'rst', 'blk'];
      outKeys.forEach((k) => {
        let p = updatedScreen.pins[k];
        if (p !== undefined && p >= 0 && (assigned.has(p) || isInputOnlyPin(family, p))) {
          p = allocateNextFreePin(assigned, family, true);
          updatedScreen.pins[k] = p;
        }
        if (p !== undefined && p >= 0) assigned.add(p);
      });
      if (updatedScreen.pins.busy >= 0 && assigned.has(updatedScreen.pins.busy)) {
        updatedScreen.pins.busy = allocateNextFreePin(assigned, family, false);
        if (updatedScreen.pins.busy >= 0) assigned.add(updatedScreen.pins.busy);
      }
    }
  }

  // Add-on LoRa and microSD pins are user-wired: keep them and move switches / LEDs off them
  const addonLora = config.addons?.lora;
  if (addonLora?.enabled) {
    const lp = addonLora.pins;
    (addonLora.chip.includes('uart') ? [lp.tx, lp.rx, lp.aux, lp.m0, lp.m1] : [lp.cs, lp.rst, lp.dio1, lp.busy]).forEach(
      (p) => p >= 0 && assigned.add(p)
    );
  }
  const addonSd = config.addons?.sd;
  if (addonSd?.enabled) [addonSd.pins.cs, addonSd.pins.cd].forEach((p) => p >= 0 && assigned.add(p));

  // 8. Reallocate User Switches (can use input-only pins like 34, 36, 39 on ESP32 or free GPIOs)
  const updatedSwitches: SwitchItemConfig[] = (config.switches || []).map((sw) => {
    let g1 = sw.gpio1;
    if (g1 < 0 || assigned.has(g1)) {
      g1 = allocateNextFreePin(assigned, family, false);
    }
    if (g1 >= 0) assigned.add(g1);

    let g2 = sw.gpio2;
    if (g2 !== undefined && g2 >= 0) {
      if (assigned.has(g2) || g2 === g1) {
        g2 = allocateNextFreePin(assigned, family, false);
      }
      if (g2 >= 0) assigned.add(g2);
    }

    let g3 = sw.gpio3;
    if (g3 !== undefined && g3 >= 0) {
      if (assigned.has(g3) || g3 === g1 || g3 === g2) {
        g3 = allocateNextFreePin(assigned, family, false);
      }
      if (g3 >= 0) assigned.add(g3);
    }

    let g4 = sw.gpio4;
    if (g4 !== undefined && g4 >= 0) {
      if (assigned.has(g4) || g4 === g1 || g4 === g2 || g4 === g3) {
        g4 = allocateNextFreePin(assigned, family, false);
      }
      if (g4 >= 0) assigned.add(g4);
    }

    return {
      ...sw,
      gpio1: g1,
      gpio2: g2,
      gpio3: g3,
      gpio4: g4,
    };
  });

  // 9. Reallocate User LEDs (STRICTLY OUTPUT ONLY: cannot use 34-39 on ESP32 or any assigned pins)
  const updatedLeds: LedItemConfig[] = (config.leds || []).map((led) => {
    if (led.type === 'rgb_discrete') {
      const curRgb = led.rgbPins || { r: 4, g: 16, b: 17 };
      let r = curRgb.r;
      if (r < 0 || assigned.has(r) || isInputOnlyPin(family, r)) {
        r = allocateNextFreePin(assigned, family, true);
      }
      if (r >= 0) assigned.add(r);

      let g = curRgb.g;
      if (g < 0 || assigned.has(g) || isInputOnlyPin(family, g)) {
        g = allocateNextFreePin(assigned, family, true);
      }
      if (g >= 0) assigned.add(g);

      let b = curRgb.b;
      if (b < 0 || assigned.has(b) || isInputOnlyPin(family, b)) {
        b = allocateNextFreePin(assigned, family, true);
      }
      if (b >= 0) assigned.add(b);

      return {
        ...led,
        pin: r,
        rgbPins: { r, g, b },
      };
    } else {
      let p = led.pin;
      if (p < 0 || assigned.has(p) || isInputOnlyPin(family, p)) {
        p = allocateNextFreePin(assigned, family, true);
      }
      if (p >= 0) assigned.add(p);
      return {
        ...led,
        pin: p,
      };
    }
  });

  return {
    ...config,
    pins: {
      ...config.pins,
      gnssTx: newGnssTx,
      gnssRx: newGnssRx,
      i2cSda: newSda,
      i2cScl: newScl,
      gnssPps: newPps,
      statusLed: newStatusLed,
      sdCs: newSdCs,
      loraCs: newLoraCs,
    },
    addons: {
      ...config.addons,
      screen: updatedScreen,
    },
    switches: updatedSwitches,
    leds: updatedLeds,
  };
}
