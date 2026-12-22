import React, { useState } from 'react';
import { Cpu, ChevronDown, ChevronUp, RotateCcw, Info } from 'lucide-react';
import { BoardDefinition, FirmwareHwConfig, SystemConfiguration } from '../types/config';
import {
  FIRMWARE_TIER_LABEL,
  FW_HW_SETTINGS,
  FW_PIN_SETTINGS,
  FirmwareHwSetting,
  LITE_AT_PIN_NAMES,
  boardFirmwarePins,
  firmwareHwDefaults,
  getFirmwareBoard,
  hwValue,
  macroKey,
  managedPinKeys,
} from '../data/firmware';

interface Props {
  selectedBoard: BoardDefinition;
  config: SystemConfiguration;
  onChangeConfig: (newConfig: SystemConfiguration) => void;
}

// Buttons, LEDs and the strip come from the Switches & LEDs editor; everything else is edited here
const FROM_SWITCH_LED_EDITOR = /^(btnFunc\d|ledFunc\d|ledActiveLowMask|stripType|stripCount)$/;
const GROUPS = ['Display and touch', 'LoRa corrections link', 'Power and battery', 'GNSS receiver', 'Buttons and LEDs'];
// Settings RTK Lite has an AT command for (Firmware/RTK_Lite/LiteSettings.cpp)
const LITE_HW_KEYS = new Set([
  'displayType',
  'displayRotation',
  'displayI2cAddr',
  'loraType',
  'loraTcxoV',
  'batteryDividerRatio',
  'statusLedActiveLow',
  'gnssUart',
]);

/**
 * The RTK Everywhere DIY Hardware settings of the board profile (tools/boards.json): display, touch, LoRa
 * radio, power controller and the board's fixed pins. Option lists are the firmware enums (DiyTypes.h);
 * changes are written to user_config.h as DIY_HW_<KEY> / DIY_PIN_<KEY>.
 */
export const FirmwareHardwareEditor: React.FC<Props> = ({ selectedBoard, config, onChangeConfig }) => {
  const [open, setOpen] = useState<boolean>(true);
  const [pinsOpen, setPinsOpen] = useState<boolean>(false);
  const fw = getFirmwareBoard(selectedBoard.id);
  if (!fw) return null;

  const current: FirmwareHwConfig =
    config.firmwareHw && config.firmwareHw.boardId === fw.id ? config.firmwareHw : firmwareHwDefaults(selectedBoard.id);
  const pins = boardFirmwarePins(selectedBoard.id, current);
  const managed = managedPinKeys(fw.tier);
  const isLite = fw.tier === 'lite';

  const setHw = (key: string, value: number | boolean) =>
    onChangeConfig({ ...config, firmwareHw: { ...current, hw: { ...current.hw, [key]: value } } });
  const setPin = (key: string, value: number) =>
    onChangeConfig({ ...config, firmwareHw: { ...current, pins: { ...current.pins, [key]: value } } });
  const reset = () => onChangeConfig({ ...config, firmwareHw: firmwareHwDefaults(selectedBoard.id) });

  const isDefault = (s: FirmwareHwSetting) => hwValue(current, s.key) === (fw.hw[s.key] ?? s.fallback);

  const renderHw = (s: FirmwareHwSetting) => {
    const v = hwValue(current, s.key);
    const changed = !isDefault(s);
    return (
      <div key={s.key} className="space-y-1">
        <label className="text-[11px] text-slate-400 flex items-center justify-between gap-2">
          <span>{s.label}</span>
          <span className={`font-mono text-[9px] ${changed ? 'text-amber-400' : 'text-slate-600'}`}>
            DIY_HW_{macroKey(s.key)}
          </span>
        </label>
        {s.kind === 'select' && s.options ? (
          <select
            value={Number(v)}
            onChange={(e) => setHw(s.key, parseInt(e.target.value))}
            className="w-full bg-slate-900 border border-slate-700 rounded px-2 py-1 text-xs text-white font-mono"
          >
            {s.options.map((o) => (
              <option key={o.value} value={o.value}>
                {o.value} - {o.label}
              </option>
            ))}
          </select>
        ) : s.kind === 'check' ? (
          <input
            type="checkbox"
            checked={Boolean(v)}
            onChange={(e) => setHw(s.key, e.target.checked)}
            className="accent-cyan-500 w-4 h-4"
          />
        ) : (
          <input
            type="number"
            step={s.kind === 'float' ? '0.1' : '1'}
            value={Number(v)}
            onChange={(e) => {
              const n = s.kind === 'float' ? parseFloat(e.target.value) : parseInt(e.target.value);
              setHw(s.key, Number.isFinite(n) ? n : 0);
            }}
            className="w-full bg-slate-900 border border-slate-700 rounded px-2 py-1 text-xs text-white font-mono"
          />
        )}
      </div>
    );
  };

  const hwSettings = FW_HW_SETTINGS.filter(
    (s) => !FROM_SWITCH_LED_EDITOR.test(s.key) && (!isLite || LITE_HW_KEYS.has(s.key))
  );
  // RTK Lite: only the pins it has an AT setting for
  const pinSettings = FW_PIN_SETTINGS.filter((s) => !managed.has(s.key) && (!isLite || s.key in LITE_AT_PIN_NAMES));

  return (
    <div className="bg-slate-900 border border-slate-800 rounded-xl overflow-hidden shadow-md">
      <div
        className="px-5 py-3.5 bg-gradient-to-r from-slate-900 via-slate-900 to-slate-950 flex items-center justify-between cursor-pointer border-b border-slate-800"
        onClick={() => setOpen(!open)}
      >
        <div className="flex items-center space-x-3">
          <div className="p-2 bg-cyan-500/10 text-cyan-400 rounded-lg border border-cyan-500/20">
            <Cpu className="w-4 h-4" />
          </div>
          <div>
            <div className="flex flex-wrap items-center gap-2">
              <h4 className="text-sm font-semibold text-white">Firmware DIY Hardware (display, touch, LoRa, power)</h4>
              <span
                className={`text-[10px] font-bold px-2 py-0.5 rounded border ${
                  isLite
                    ? 'bg-amber-950/70 text-amber-300 border-amber-800'
                    : 'bg-emerald-950/70 text-emerald-300 border-emerald-800'
                }`}
              >
                {FIRMWARE_TIER_LABEL[fw.tier]}
              </span>
              <span className="text-[10px] font-mono px-2 py-0.5 rounded bg-slate-800 text-slate-300">target {fw.target}</span>
            </div>
            <p className="text-[11px] text-slate-400">
              Board profile defaults from tools/boards.json. Choices use the firmware numbers (DiyTypes.h) and are written to
              user_config.h{isLite ? ' (RTK Lite: as AT commands)' : ''}.
            </p>
          </div>
        </div>
        <button className="text-slate-400 hover:text-white p-1">
          {open ? <ChevronUp className="w-4 h-4" /> : <ChevronDown className="w-4 h-4" />}
        </button>
      </div>

      {open && (
        <div className="p-5 space-y-4 text-xs">
          {fw.notes && (
            <div className="flex items-start gap-2 p-3 bg-slate-950 rounded-lg border border-slate-800 text-[11px] text-slate-300">
              <Info className="w-3.5 h-3.5 text-cyan-400 shrink-0 mt-0.5" />
              <span>{fw.notes}</span>
            </div>
          )}
          {isLite && (
            <p className="text-[11px] text-amber-300/90">
              RTK Lite keeps its own board defaults (Firmware/RTK_Lite/LiteBoards.h) for anything not set here; only values you
              change are sent as AT commands (docs/RTK_LITE.md).
            </p>
          )}

          {GROUPS.map((g) => {
            const items = hwSettings.filter((s) => s.group === g);
            if (!items.length) return null;
            return (
              <div key={g} className="bg-slate-950 p-3.5 rounded-lg border border-slate-800 space-y-2">
                <h5 className="font-semibold text-slate-200">{g}</h5>
                <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-3 gap-3">{items.map(renderHw)}</div>
              </div>
            );
          })}
          <p className="text-[11px] text-slate-500">
            Button and LED functions, the LED polarity and the addressable strip are set in Switches & Status LEDs below.
          </p>

          <div className="bg-slate-950 rounded-lg border border-slate-800">
            <button
              type="button"
              onClick={() => setPinsOpen(!pinsOpen)}
              className="w-full px-3.5 py-2.5 flex items-center justify-between text-slate-200 font-semibold"
            >
              <span>Board hardware pins ({pinSettings.filter((s) => (pins[s.key] ?? -1) >= 0).length} in use)</span>
              {pinsOpen ? <ChevronUp className="w-4 h-4" /> : <ChevronDown className="w-4 h-4" />}
            </button>
            {pinsOpen && (
              <div className="px-3.5 pb-3.5 grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-3 gap-2">
                {pinSettings.map((s) => {
                  const v = pins[s.key] ?? -1;
                  const def = fw.pins[s.key] ?? -1;
                  return (
                    <label key={s.key} className="flex items-center justify-between gap-2 text-[11px] text-slate-400">
                      <span className="truncate" title={`DIY_PIN_${macroKey(s.key)}: ${s.label}`}>
                        {s.label}
                      </span>
                      <input
                        type="number"
                        min={-1}
                        value={v}
                        onChange={(e) => {
                          const n = parseInt(e.target.value);
                          setPin(s.key, Number.isFinite(n) ? n : -1);
                        }}
                        className={`w-16 bg-slate-900 border rounded px-1.5 py-0.5 font-mono text-xs ${
                          v !== def ? 'border-amber-500 text-amber-300' : 'border-slate-700 text-white'
                        }`}
                      />
                    </label>
                  );
                })}
                <p className="sm:col-span-2 lg:col-span-3 text-[10px] text-slate-500">
                  GNSS, I2C, status LED and SD CS are in the Pin Routing Matrix; buttons and LEDs in Switches & Status LEDs. -1 = not
                  connected.
                </p>
              </div>
            )}
          </div>

          <div className="flex justify-end">
            <button
              type="button"
              onClick={reset}
              className="px-3 py-1.5 bg-slate-800 hover:bg-slate-700 text-slate-200 rounded-lg border border-slate-700 flex items-center gap-1.5"
            >
              <RotateCcw className="w-3.5 h-3.5" /> Reset to board profile
            </button>
          </div>
        </div>
      )}
    </div>
  );
};
