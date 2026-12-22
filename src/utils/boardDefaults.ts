// Board selection: pre-fill the Studio configuration from the firmware board profile
// (FIRMWARE_BOARDS, generated from tools/boards.json): core pins, onboard buttons / LEDs / NeoPixel,
// and the display, touch, LoRa and power choices (config.firmwareHw).
import { FirmwareBoardPins } from '../data/boardPins.generated';
import {
  ADDON_SCREEN_TO_FW,
  LED_FUNCTION_TO_FW,
  LORA_CHIP_TO_FW,
  STRIP_PROTOCOL_TO_FW,
  SWITCH_FUNCTION_TO_FW,
  firmwareHwDefaults,
  getFirmwareBoard,
} from '../data/firmware';
import { LED_FUNCTIONS } from '../data/accessories';
import {
  BoardDefinition,
  LedFunction,
  LedItemConfig,
  SwitchFunction,
  SwitchItemConfig,
  SystemConfiguration,
} from '../types/config';
import { resolveAllPinConflicts } from './pinAllocator';

const ONBOARD_PREFIX = 'fw_';
export const isOnboardItem = (id: string) => id.startsWith(ONBOARD_PREFIX);

const inverse = <K extends string>(m: Record<K, number>): Map<number, K> =>
  new Map((Object.entries(m) as [K, number][]).map(([k, v]) => [v, k]));
const FW_TO_SWITCH = inverse<SwitchFunction>(SWITCH_FUNCTION_TO_FW);
const FW_TO_LED = inverse<LedFunction>(LED_FUNCTION_TO_FW);
const FW_TO_STRIP = inverse<NonNullable<LedItemConfig['stripProtocol']>>(STRIP_PROTOCOL_TO_FW);

const button = (id: string, label: string, gpio: number, fn: SwitchFunction): SwitchItemConfig => ({
  id: ONBOARD_PREFIX + id,
  label: `${label} (GPIO ${gpio})`,
  poleType: 'spst',
  actionType: 'momentary',
  contactType: 'normally_open',
  style: 'push_button',
  function: fn,
  gpio1: gpio,
  pullMode: 'pullup',
  debounceMs: 50,
  notes: 'Onboard button from the firmware board profile (tools/boards.json)',
});

/** Onboard buttons of the board profile as Studio switches (full: btn0..3 + btnFunc; RTK Lite: button / button2). */
export function onboardSwitches(fw: FirmwareBoardPins): SwitchItemConfig[] {
  const out: SwitchItemConfig[] = [];
  if (fw.tier === 'lite') {
    // RTK Lite defaults (Firmware/RTK_Lite/LiteSettings.cpp): button = Bluetooth pairing, button 2 = restart tilt
    if ((fw.pins.button ?? -1) >= 0) out.push(button('button', 'Onboard button', fw.pins.button, 'bt_pairing'));
    if ((fw.pins.button2 ?? -1) >= 0) out.push(button('button2', 'Onboard button 2', fw.pins.button2, 'zero_tilt_imu'));
    return out;
  }
  for (let i = 0; i < 4; i++) {
    const pin = fw.pins[`btn${i}`] ?? -1;
    const fn = FW_TO_SWITCH.get(Number(fw.hw[`btnFunc${i}`] ?? 0));
    if (pin >= 0 && fn) out.push(button(`btn${i}`, `Onboard button ${i + 1}`, pin, fn));
  }
  return out;
}

/** Onboard LEDs and NeoPixel of the board profile as Studio LEDs. */
export function onboardLeds(fw: FirmwareBoardPins): LedItemConfig[] {
  const out: LedItemConfig[] = [];
  const mask = Number(fw.hw.ledActiveLowMask ?? 0);
  if (fw.tier === 'full') {
    for (let i = 0; i < 4; i++) {
      const pin = fw.pins[`led${i}`] ?? -1;
      const fn = FW_TO_LED.get(Number(fw.hw[`ledFunc${i}`] ?? 0));
      if (pin < 0 || !fn) continue;
      out.push({
        id: `${ONBOARD_PREFIX}led${i}`,
        label: `Onboard LED ${i + 1} (GPIO ${pin})`,
        type: 'discrete_single',
        color: LED_FUNCTIONS.find((f) => f.id === fn)?.defaultColor ?? 'green',
        function: fn,
        pin,
        activeHigh: (mask & (1 << i)) === 0,
        resistorValue: 'On the board',
        resistorNote: 'Onboard LED: the board already has its series resistor',
      });
    }
  }
  const stripPin = fw.tier === 'lite' ? fw.pins.rgbLed ?? -1 : fw.pins.stripData ?? -1;
  const stripType = fw.tier === 'lite' ? 1 : Number(fw.hw.stripType ?? 0);
  if (stripPin >= 0 && stripType > 0) {
    out.push({
      id: `${ONBOARD_PREFIX}strip`,
      label: `Onboard RGB LED (GPIO ${stripPin})`,
      type: 'addressable_strip',
      color: 'rgb_multi',
      function: 'rtk_fix_status',
      pin: stripPin,
      stripPixelCount: Number(fw.hw.stripCount ?? 1) || 1,
      stripProtocol: FW_TO_STRIP.get(stripType) ?? 'ws2812b',
      activeHigh: true,
      resistorValue: 'On the board',
      resistorNote: 'Onboard addressable LED (pixel 1 = RTK fix, 2 = Bluetooth, ...)',
    });
  }
  return out;
}

/**
 * New configuration for a selected board: pins from the (firmware-synced) board defaults, the board
 * profile's display / touch / LoRa / power choices in config.firmwareHw, onboard buttons and LEDs first in
 * the switch / LED lists (user-added ones are kept and moved off conflicting pins).
 */
export function applyBoardSelection(prev: SystemConfiguration, board: BoardDefinition): SystemConfiguration {
  const fw = getFirmwareBoard(board.id);
  const noClassic = !board.hasBluetoothClassic;
  const firmwareHw = firmwareHwDefaults(board.id);
  const onboardDisplay = Number(fw?.hw.displayType ?? 0) > 0;
  const onboardLora = Number(fw?.hw.loraType ?? 0) > 0;

  // The firmware drives one display and one LoRa radio: the board's own one wins after a board change
  const screen = { ...prev.addons.screen, enabled: prev.addons.screen.enabled && !onboardDisplay };
  if (screen.enabled) firmwareHw.hw.displayType = ADDON_SCREEN_TO_FW[screen.type];
  const lora = { ...prev.addons.lora, enabled: prev.addons.lora.enabled && !onboardLora };
  if (lora.enabled) firmwareHw.hw.loraType = LORA_CHIP_TO_FW[lora.chip];

  // microSD: the board's slot / SPI plan when it has one
  const fp = fw?.pins ?? {};
  const boardSd = (fp.sdCs ?? -1) >= 0;
  const sd = {
    ...prev.addons.sd,
    // Only boards whose profile has SD pins (an unknown slot would get the previous board's SPI pins)
    enabled: boardSd && (board.hasMicroSD || prev.addons.sd.enabled),
    pins: boardSd
      ? {
          ...prev.addons.sd.pins,
          cs: fp.sdCs,
          sck: fp.spiSck ?? prev.addons.sd.pins.sck,
          mosi: fp.spiMosi ?? prev.addons.sd.pins.mosi,
          miso: fp.spiMiso ?? prev.addons.sd.pins.miso,
        }
      : prev.addons.sd.pins,
  };

  const candidate: SystemConfiguration = {
    ...prev,
    boardId: board.id,
    btMode: noClassic && (prev.btMode === 'classic_spp' || prev.btMode === 'ble_and_spp') ? 'ble_only' : prev.btMode,
    pins: {
      gnssTx: board.defaultPins.gnssTx,
      gnssRx: board.defaultPins.gnssRx,
      gnssReset: board.defaultPins.gnssReset ?? -1,
      gnssPps: board.defaultPins.gnssPps ?? -1,
      i2cSda: board.defaultPins.i2cSda ?? 21,
      i2cScl: board.defaultPins.i2cScl ?? 22,
      sdCs: board.defaultPins.sdCs ?? -1,
      loraCs: board.defaultPins.loraCs ?? -1,
      statusLed: board.defaultPins.ledStatus ?? -1,
    },
    addons: { ...prev.addons, screen, lora, sd },
    switches: fw
      ? [...onboardSwitches(fw), ...(prev.switches || []).filter((s) => !isOnboardItem(s.id))]
      : prev.switches,
    leds: fw ? [...onboardLeds(fw), ...(prev.leds || []).filter((l) => !isOnboardItem(l.id))] : prev.leds,
    firmwareHw,
    features: {
      ...prev.features,
      enableTouchUI: !!board.hasDisplay,
      enableSdLogging: sd.enabled,
      enableLoRa: board.hasLoRa || lora.enabled,
      enableWebServer: board.flashSizeMB > 4,
    },
  };

  // Move user-added peripherals, switches and LEDs off the new board's hardware pins
  return resolveAllPinConflicts(candidate, board);
}
