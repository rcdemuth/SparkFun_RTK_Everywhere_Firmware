import React, { useState, useEffect, useRef } from 'react';
import { generateFirmwareUserConfig, generateLiteAtCommands } from '../utils/codeGenerator';
import {
  FIRMWARE_TIER_LABEL,
  buildCommandFor,
  esptoolChip,
  firmwareArtifacts,
  flashMethodForChip,
  getFirmwareBoard,
} from '../data/firmware';
import { ESPLoader, Transport } from 'esptool-js';
import {
  Cloud,
  Cpu,
  Play,
  CheckCircle2,
  AlertCircle,
  ExternalLink,
  Copy,
  Check,
  Download,
  Terminal,
  Settings,
  RefreshCw,
  Zap,
  Usb,
  Clock,
  Radio,
  FileCode,
  Shield,
  Layers,
  Sparkles,
} from 'lucide-react';
import { BoardDefinition, GnssChipDefinition, SystemConfiguration } from '../types/config';
import { generateCppHeader, generateBoardConfigJson } from '../utils/codeGenerator';

interface Props {
  selectedBoard: BoardDefinition;
  selectedGnss: GnssChipDefinition;
  config: SystemConfiguration;
  onClose?: () => void;
}

type TabType = 'api_dispatch' | 'github_direct' | 'web_serial' | 'workflow_yaml';

interface WorkflowRunStatus {
  id?: number;
  status: 'idle' | 'dispatching' | 'queued' | 'in_progress' | 'completed' | 'failure';
  conclusion?: string | null;
  html_url?: string;
  elapsedSeconds: number;
  message?: string;
  artifactsUrl?: string;
}

export const CloudCompilerModal: React.FC<Props> = ({
  selectedBoard,
  selectedGnss,
  config,
}) => {
  const [activeTab, setActiveTab] = useState<TabType>('api_dispatch');

  // Firmware for this board (tools/boards.json): RTK Everywhere targets are built with tools/build.sh,
  // RTK Lite targets with tools/build_lite.sh; the build and the release assets use the target name.
  const fwBoard = getFirmwareBoard(selectedBoard.id);
  const target = fwBoard?.target ?? selectedBoard.id;
  const tier = fwBoard?.tier ?? 'full';
  const isLite = tier === 'lite';
  const buildCommand = fwBoard ? buildCommandFor(fwBoard) : `tools/build.sh ${target}`;
  const artifacts = fwBoard ? firmwareArtifacts(fwBoard) : { folder: `build/${target}/`, files: [] as string[] };
  const flashMethod = flashMethodForChip(fwBoard?.chip ?? 'esp32');
  const esp = esptoolChip(fwBoard?.chip ?? 'esp32');
  const liteAt = isLite ? generateLiteAtCommands(config, selectedBoard, selectedGnss) : [];
  const [copiedAt, setCopiedAt] = useState<boolean>(false);
  const [repo, setRepo] = useState<string>(() => {
    return localStorage.getItem('rtk_gh_repo') || 'rcdemuth/SparkFun_RTK_Everywhere_Firmware';
  });
  const [token, setToken] = useState<string>(() => {
    return localStorage.getItem('rtk_gh_token') || '';
  });
  const [saveToken, setSaveToken] = useState<boolean>(true);

  // Workflow live status
  const [runStatus, setRunStatus] = useState<WorkflowRunStatus>({
    status: 'idle',
    elapsedSeconds: 0,
  });
  const [pollIntervalId, setPollIntervalId] = useState<any>(null);

  // Web Serial Flasher states
  const [serialSupported, setSerialSupported] = useState<boolean>(true);
  const [selectedBinFile, setSelectedBinFile] = useState<File | null>(null);
  const [flashOffset, setFlashOffset] = useState<string>('0x0000');
  const [flashBaud, setFlashBaud] = useState<number>(921600);
  const [flashStatus, setFlashStatus] = useState<'idle' | 'connecting' | 'flashing' | 'done' | 'error'>('idle');
  const [flashProgress, setFlashProgress] = useState<number>(0);
  const [flashLogs, setFlashLogs] = useState<string[]>([]);
  const terminalBottomRef = useRef<HTMLDivElement>(null);

  // Copy states
  const [copiedInputs, setCopiedInputs] = useState<boolean>(false);
  const [copiedYaml, setCopiedYaml] = useState<boolean>(false);

  useEffect(() => {
    setSerialSupported('serial' in navigator);
  }, []);

  useEffect(() => {
    if (saveToken && token) {
      localStorage.setItem('rtk_gh_token', token);
    } else if (!saveToken) {
      localStorage.removeItem('rtk_gh_token');
    }
  }, [token, saveToken]);

  useEffect(() => {
    if (repo) {
      localStorage.setItem('rtk_gh_repo', repo);
    }
  }, [repo]);

  // Clean up poll timer
  useEffect(() => {
    return () => {
      if (pollIntervalId) clearInterval(pollIntervalId);
    };
  }, [pollIntervalId]);

  // Scroll flash terminal
  useEffect(() => {
    if (terminalBottomRef.current) {
      terminalBottomRef.current.scrollIntoView({ behavior: 'smooth' });
    }
  }, [flashLogs]);

  // Prepare header base64 payload
  // The firmware only reads the DIY_* macros: send the compact user_config.h (see codeGenerator.ts)
  const cppHeader = generateFirmwareUserConfig(config, selectedBoard, selectedGnss);
  const b64Header = btoa(unescape(encodeURIComponent(cppHeader)));
  const jsonConfig = generateBoardConfigJson(config, selectedBoard, selectedGnss);

  // Determine comms label
  const primaryComms = config.defaultComms?.roverCorrectionSource?.includes('lora')
    ? 'lora'
    : config.defaultComms?.roverCorrectionSource?.includes('wifi')
    ? 'wifi'
    : config.defaultComms?.roverCorrectionSource?.includes('esp_now')
    ? 'esp_now'
    : 'bluetooth';

  const dispatchPayload = {
    ref: 'main',
    inputs: {
      // Firmware target name (FIRMWARE_BOARDS.target), not the Studio card id
      board_id: target,
      operating_mode: config.deviceRole === 'base' ? 'base_station' : 'rover',
      primary_comms: primaryComms,
      gnss_model: selectedGnss.id,
      custom_config_b64: b64Header,
      board_config_json: jsonConfig,
    },
  };

  const handleStartCloudBuild = async () => {
    if (!token) {
      alert('Please enter a GitHub Personal Access Token (PAT) with "workflow" or "actions:write" permissions to trigger the workflow automatically.');
      return;
    }

    const cleanRepo = repo.trim().replace(/^https?:\/\/github\.com\//, '').replace(/\/$/, '');
    if (!cleanRepo || !cleanRepo.includes('/')) {
      alert('Please enter a valid GitHub repository in the form "owner/repository" (e.g. your-username/SparkFun_RTK_Everywhere_Firmware)');
      return;
    }

    setRunStatus({
      status: 'dispatching',
      elapsedSeconds: 0,
      message: 'Dispatching workflow request to GitHub Actions...',
    });

    try {
      const dispatchUrl = `https://api.github.com/repos/${cleanRepo}/actions/workflows/compile_firmware.yml/dispatches`;
      const response = await fetch(dispatchUrl, {
        method: 'POST',
        headers: {
          Accept: 'application/vnd.github+json',
          Authorization: `Bearer ${token.trim()}`,
          'X-GitHub-Api-Version': '2022-11-28',
        },
        body: JSON.stringify(dispatchPayload),
      });

      if (!response.ok) {
        const errorData = await response.json().catch(() => ({}));
        throw new Error(errorData.message || `GitHub API returned HTTP ${response.status}`);
      }

      setRunStatus({
        status: 'queued',
        elapsedSeconds: 1,
        message: 'Workflow dispatched successfully! Waiting for GitHub runner to spin up...',
      });

      // Start elapsed timer and poll for the run
      const startTime = Date.now();
      const interval = setInterval(async () => {
        const elapsed = Math.floor((Date.now() - startTime) / 1000);
        try {
          const runsUrl = `https://api.github.com/repos/${cleanRepo}/actions/runs?workflow_id=compile_firmware.yml&per_page=1`;
          const runsRes = await fetch(runsUrl, {
            headers: {
              Accept: 'application/vnd.github+json',
              Authorization: `Bearer ${token.trim()}`,
              'X-GitHub-Api-Version': '2022-11-28',
            },
          });

          if (runsRes.ok) {
            const data = await runsRes.json();
            const latestRun = data.workflow_runs?.[0];

            if (latestRun) {
              const runAgeSec = Math.floor((Date.now() - new Date(latestRun.created_at).getTime()) / 1000);
              // Check if this run was started within the last 2 minutes
              if (runAgeSec < 180) {
                if (latestRun.status === 'completed') {
                  clearInterval(interval);
                  setRunStatus({
                    id: latestRun.id,
                    status: latestRun.conclusion === 'success' ? 'completed' : 'failure',
                    conclusion: latestRun.conclusion,
                    html_url: latestRun.html_url,
                    elapsedSeconds: elapsed,
                    message:
                      latestRun.conclusion === 'success'
                        ? 'Firmware compilation completed successfully!'
                        : `Build failed with status: ${latestRun.conclusion}`,
                    artifactsUrl: `${latestRun.html_url}#artifacts`,
                  });
                  return;
                } else {
                  setRunStatus({
                    id: latestRun.id,
                    status: 'in_progress',
                    html_url: latestRun.html_url,
                    elapsedSeconds: elapsed,
                    message: `Compiler active on GitHub runner: ${latestRun.name || 'Building binaries...'}`,
                  });
                  return;
                }
              }
            }
          }
        } catch (e) {
          console.warn('Poll error:', e);
        }

        setRunStatus((prev) => ({ ...prev, elapsedSeconds: elapsed }));
      }, 4000);

      setPollIntervalId(interval);
    } catch (err: any) {
      setRunStatus({
        status: 'failure',
        elapsedSeconds: 0,
        message: `Failed to trigger workflow: ${err.message}`,
      });
    }
  };

  const handleCopyInputs = () => {
    const text = JSON.stringify(dispatchPayload.inputs, null, 2);
    navigator.clipboard.writeText(text);
    setCopiedInputs(true);
    setTimeout(() => setCopiedInputs(false), 2000);
  };

  // Web Serial flasher using Espressif's esptool-js (ROM bootloader protocol, compressed writes, MD5 verify).
  // 2026-12-22 fix: the AI Studio version streamed the raw .bin to the serial port and printed
  // "Hash matches" without programming anything.
  const handleConnectAndFlash = async () => {
    if (!selectedBinFile) {
      alert('Please choose a .bin firmware file to flash.');
      return;
    }

    if (!('serial' in navigator)) {
      alert('Web Serial is only supported in modern Chromium browsers (Chrome, Edge, Brave, Opera).');
      return;
    }

    const log = (line: string) => setFlashLogs((prev) => [...prev, line]);
    setFlashLogs([`[INFO] Select the board's serial port...`]);
    setFlashStatus('connecting');
    setFlashProgress(5);

    let transport: Transport | null = null;
    try {
      const port = await (navigator as any).serial.requestPort();
      transport = new Transport(port, false);
      const terminal = {
        clean: () => undefined,
        writeLine: (data: string) => log(data),
        write: (data: string) => {
          if (data.trim().length) log(data);
        },
      };
      const loader = new ESPLoader({ transport, baudrate: flashBaud, romBaudrate: 115200, terminal });
      const chip = await loader.main();
      log(`[OK] Connected to ${chip}`);
      setFlashProgress(15);

      const address = parseInt(flashOffset, 16) || 0;
      const data = new Uint8Array(await selectedBinFile.arrayBuffer());
      log(`[INFO] Writing "${selectedBinFile.name}" (${(data.length / 1024).toFixed(1)} KB) at 0x${address.toString(16)}`);
      setFlashStatus('flashing');
      await loader.writeFlash({
        fileArray: [{ data, address }],
        flashMode: 'keep',
        flashFreq: 'keep',
        flashSize: 'keep',
        eraseAll: false,
        compress: true,
        reportProgress: (_i: number, written: number, total: number) =>
          setFlashProgress(Math.round(15 + (written / total) * 80)),
      });
      log('[OK] Write complete and verified by the ROM/stub. Resetting the board...');
      await loader.after('hard_reset');
      await transport.disconnect();
      setFlashProgress(100);
      setFlashStatus('done');
      log('[SUCCESS] Board programmed. Connect to its Wi-Fi AP or Bluetooth to configure it.');
    } catch (err: any) {
      setFlashStatus('error');
      log(`[ERROR] Flash aborted: ${err?.message ?? err}`);
      try {
        await transport?.disconnect();
      } catch (e) {
        /* already closed */
      }
    }
  };

  const workflowYamlContent = `# The cloud compiler runs .github/workflows/compile_firmware.yml in your repository.
# Board: ${selectedBoard.name}
# Firmware: ${FIRMWARE_TIER_LABEL[tier]}, target ${target}
# Build command: ${buildCommand}
#   RTK Everywhere targets (tools/targets.txt): tools/setup-toolchain.sh, then tools/build.sh <target>
#     with the user_config.h generated here (DIY_PIN_* / DIY_HW_* overrides) -> build/<target>/
#   RTK Lite targets (tools/targets_lite.txt): tools/setup-toolchain-lite.sh, then tools/build_lite.sh <target>
#     -> build/lite/<target>/. RTK Lite reads no user_config.h: apply the AT commands after flashing.
# Inputs sent: board_id=${target}, gnss_model=${selectedGnss.id}, operating_mode, primary_comms,
# custom_config_b64 (user_config.h), board_config_json.
# Output files: ${artifacts.files.join(', ')}
# ${
    flashMethod === 'esptool'
      ? 'Flash *_merged_flash_at_0x0.bin at 0x0 with the Web Serial flasher (esptool-js).'
      : flashMethod === 'uf2'
      ? 'Flash the .uf2 by copying it onto the RPI-RP2 / RP2350 drive (hold BOOTSEL while plugging in).'
      : 'Flash the .uf2 onto the UF2 bootloader drive (double-tap RESET) or the .zip with adafruit-nrfutil / BLE DFU.'
  }`;

  return (
    <div className="bg-slate-900 border border-slate-800 rounded-xl overflow-hidden shadow-2xl space-y-0">
      {/* Top Banner */}
      <div className="bg-gradient-to-r from-cyan-950 via-slate-900 to-blue-950 px-5 py-4 border-b border-cyan-500/20 flex flex-wrap items-center justify-between gap-4">
        <div className="flex items-center space-x-3">
          <div className="p-2.5 bg-cyan-500/10 border border-cyan-500/30 rounded-lg text-cyan-400">
            <Cloud className="w-6 h-6 animate-pulse" />
          </div>
          <div>
            <div className="flex items-center gap-2">
              <h2 className="text-base font-bold text-white tracking-wide">
                Live Cloud Firmware Compiler
              </h2>
              <span className="px-2 py-0.5 text-[10px] uppercase font-bold tracking-wider bg-emerald-500/20 text-emerald-400 border border-emerald-500/30 rounded">
                Zero Arduino Install
              </span>
            </div>
            <p className="text-xs text-slate-400 mt-0.5">
              Compile and package RTK Everywhere (ESP32 / ESP32-S3) or RTK Lite firmware in GitHub Actions with custom pin maps and protocols
            </p>
          </div>
        </div>

        {/* Selected target chip summary badges */}
        <div className="flex flex-wrap items-center gap-2 text-xs">
          <div className="px-2.5 py-1 bg-slate-800/90 border border-slate-700 rounded-md text-slate-300 flex items-center gap-1.5">
            <Cpu className="w-3.5 h-3.5 text-cyan-400" />
            <span className="font-semibold text-white">{selectedBoard.name}</span>
            <span className="text-slate-500 font-mono text-[11px]">({selectedBoard.family})</span>
          </div>

          <div
            className={`px-2.5 py-1 border rounded-md flex items-center gap-1.5 ${
              isLite ? 'bg-amber-950/60 border-amber-700 text-amber-200' : 'bg-emerald-950/60 border-emerald-700 text-emerald-200'
            }`}
            title={buildCommand}
          >
            <Layers className="w-3.5 h-3.5" />
            <span className="font-semibold">{FIRMWARE_TIER_LABEL[tier]}</span>
            <span className="font-mono text-[11px] opacity-80">{target}</span>
          </div>

          <div className="px-2.5 py-1 bg-slate-800/90 border border-slate-700 rounded-md text-slate-300 flex items-center gap-1.5">
            <Radio className="w-3.5 h-3.5 text-emerald-400" />
            <span className="font-semibold text-white">{selectedGnss.name}</span>
          </div>

          <div className="px-2.5 py-1 bg-slate-800/90 border border-slate-700 rounded-md text-slate-300 flex items-center gap-1.5">
            <Zap className="w-3.5 h-3.5 text-amber-400" />
            <span className="font-semibold capitalize text-white">
              {config.deviceRole === 'base' ? 'Base Station' : 'Rover'}
            </span>
          </div>
        </div>
      </div>

      {/* Tabs */}
      <div className="bg-slate-950 px-4 py-2 border-b border-slate-800 flex items-center gap-2 text-xs overflow-x-auto">
        <button
          onClick={() => setActiveTab('api_dispatch')}
          className={`px-3.5 py-2 rounded-lg font-medium transition flex items-center gap-2 ${
            activeTab === 'api_dispatch'
              ? 'bg-cyan-500/20 text-cyan-300 border border-cyan-500/40 font-semibold'
              : 'text-slate-400 hover:text-slate-200 hover:bg-slate-900'
          }`}
        >
          <Play className="w-3.5 h-3.5" />
          <span>1-Click Live Build (API Dispatch)</span>
        </button>

        <button
          onClick={() => setActiveTab('github_direct')}
          className={`px-3.5 py-2 rounded-lg font-medium transition flex items-center gap-2 ${
            activeTab === 'github_direct'
              ? 'bg-cyan-500/20 text-cyan-300 border border-cyan-500/40 font-semibold'
              : 'text-slate-400 hover:text-slate-200 hover:bg-slate-900'
          }`}
        >
          <ExternalLink className="w-3.5 h-3.5" />
          <span>Open on GitHub (No Token Needed)</span>
        </button>

        <button
          onClick={() => setActiveTab('web_serial')}
          className={`px-3.5 py-2 rounded-lg font-medium transition flex items-center gap-2 ${
            activeTab === 'web_serial'
              ? 'bg-cyan-500/20 text-cyan-300 border border-cyan-500/40 font-semibold'
              : 'text-slate-400 hover:text-slate-200 hover:bg-slate-900'
          }`}
        >
          <Usb className="w-3.5 h-3.5" />
          <span>{flashMethod === 'esptool' ? 'Web Serial Browser Flasher' : 'Flashing (UF2 / DFU)'}</span>
        </button>

        <button
          onClick={() => setActiveTab('workflow_yaml')}
          className={`px-3.5 py-2 rounded-lg font-medium transition flex items-center gap-2 ${
            activeTab === 'workflow_yaml'
              ? 'bg-cyan-500/20 text-cyan-300 border border-cyan-500/40 font-semibold'
              : 'text-slate-400 hover:text-slate-200 hover:bg-slate-900'
          }`}
        >
          <FileCode className="w-3.5 h-3.5" />
          <span>Workflow YAML Blueprint</span>
        </button>
      </div>

      {/* Main Content Areas */}
      <div className="p-5">
        {/* TAB 1: API DISPATCH */}
        {activeTab === 'api_dispatch' && (
          <div className="space-y-5">
            <div className="grid grid-cols-1 md:grid-cols-2 gap-4">
              {/* Repo Setting */}
              <div className="bg-slate-950 p-4 rounded-lg border border-slate-800 space-y-2">
                <label className="block text-xs font-semibold text-slate-300">
                  Target GitHub Repository (Owner / Repository)
                </label>
                <input
                  type="text"
                  value={repo}
                  onChange={(e) => setRepo(e.target.value)}
                  placeholder="username/SparkFun_RTK_Everywhere_Firmware"
                  className="w-full bg-slate-900 border border-slate-700 rounded-md px-3 py-2 text-xs text-white font-mono focus:border-cyan-500 focus:outline-none"
                />
                <p className="text-[11px] text-slate-400">
                  Enter your repository name or fork where <code className="text-cyan-400">compile_firmware.yml</code> is located.
                </p>
              </div>

              {/* Personal Access Token */}
              <div className="bg-slate-950 p-4 rounded-lg border border-slate-800 space-y-2">
                <div className="flex items-center justify-between">
                  <label className="block text-xs font-semibold text-slate-300">
                    GitHub Personal Access Token (PAT)
                  </label>
                  <a
                    href="https://github.com/settings/tokens/new?scopes=repo,workflow&description=RTK_Firmware_Cloud_Compiler"
                    target="_blank"
                    rel="noopener noreferrer"
                    className="text-[11px] text-cyan-400 hover:underline flex items-center gap-1"
                  >
                    Generate Token <ExternalLink className="w-2.5 h-2.5" />
                  </a>
                </div>
                <input
                  type="password"
                  value={token}
                  onChange={(e) => setToken(e.target.value)}
                  placeholder="ghp_xxxxxxxxxxxxxxxxxxxx"
                  className="w-full bg-slate-900 border border-slate-700 rounded-md px-3 py-2 text-xs text-white font-mono focus:border-cyan-500 focus:outline-none"
                />
                <div className="flex items-center justify-between text-[11px] text-slate-400">
                  <span className="flex items-center gap-1 text-slate-400">
                    <Shield className="w-3 h-3 text-emerald-400" />
                    Needs "workflow" or "actions:write" scope.
                  </span>
                  <label className="flex items-center gap-1.5 cursor-pointer">
                    <input
                      type="checkbox"
                      checked={saveToken}
                      onChange={(e) => setSaveToken(e.target.checked)}
                      className="rounded bg-slate-900 border-slate-700 text-cyan-500 focus:ring-0"
                    />
                    <span>Save in browser</span>
                  </label>
                </div>
              </div>
            </div>

            {/* Launch Action */}
            <div className="bg-gradient-to-br from-slate-950 to-slate-900 p-5 rounded-lg border border-slate-800 flex flex-wrap items-center justify-between gap-4">
              <div className="space-y-1 max-w-xl">
                <h4 className="text-sm font-semibold text-white flex items-center gap-2">
                  <Sparkles className="w-4 h-4 text-cyan-400" />
                  Ready to compile for {selectedBoard.name}
                </h4>
                <p className="text-xs text-slate-400 leading-relaxed">
                  {isLite ? (
                    <>
                      Builds RTK Lite for target <code className="text-amber-300">{target}</code> with{' '}
                      <code className="text-cyan-300">{buildCommand}</code>. RTK Lite reads no user_config.h: the release binary is
                      the same, so your pins (TX: {config.pins.gnssTx}, RX: {config.pins.gnssRx}) and {config.deviceRole} mode are
                      applied after flashing with the AT commands below.
                    </>
                  ) : (
                    <>
                      Builds RTK Everywhere for target <code className="text-emerald-300">{target}</code> with{' '}
                      <code className="text-cyan-300">{buildCommand}</code>, injecting your pin allocation (TX: {config.pins.gnssTx},
                      RX: {config.pins.gnssRx}, SDA: {config.pins.i2cSda}, SCL: {config.pins.i2cScl}) and hardware choices as
                      user_config.h, default {config.deviceRole} mode, and packages a single 0x0 merged flash binary along with
                      partition binaries.
                    </>
                  )}
                </p>
              </div>

              <button
                onClick={handleStartCloudBuild}
                disabled={runStatus.status === 'dispatching' || runStatus.status === 'queued' || runStatus.status === 'in_progress'}
                className="px-5 py-2.5 bg-gradient-to-r from-cyan-500 to-blue-600 hover:from-cyan-400 hover:to-blue-500 disabled:opacity-50 text-white rounded-lg text-xs font-bold shadow-lg shadow-cyan-500/25 transition flex items-center gap-2"
              >
                {runStatus.status === 'dispatching' || runStatus.status === 'queued' || runStatus.status === 'in_progress' ? (
                  <>
                    <RefreshCw className="w-4 h-4 animate-spin text-white" />
                    <span>Compiling in Cloud... ({runStatus.elapsedSeconds}s)</span>
                  </>
                ) : (
                  <>
                    <Play className="w-4 h-4 fill-white text-white" />
                    <span>Start Cloud Compilation</span>
                  </>
                )}
              </button>
            </div>

            {/* Prebuilt release binaries (published per target) */}
            <div className="bg-slate-950 p-4 rounded-lg border border-slate-800 space-y-2 text-xs">
              <div className="flex flex-wrap items-center justify-between gap-2">
                <h4 className="font-semibold text-white flex items-center gap-2">
                  <Download className="w-4 h-4 text-emerald-400" />
                  Prebuilt firmware for {target}
                </h4>
                <a
                  href={`https://github.com/${repo}/releases/latest`}
                  target="_blank"
                  rel="noopener noreferrer"
                  className="text-cyan-400 hover:underline flex items-center gap-1 font-semibold"
                >
                  Open latest release <ExternalLink className="w-3 h-3" />
                </a>
              </div>
              <p className="text-[11px] text-slate-400">
                {fwBoard?.ciBuilt
                  ? 'This target is built by CI; releases publish its files per target. '
                  : 'This target is built on demand (cloud compiler or locally). '}
                Local build: <code className="text-cyan-300">{buildCommand}</code> writes{' '}
                <code className="text-slate-300">{artifacts.folder}</code>:
              </p>
              <ul className="list-disc list-inside font-mono text-[11px] text-slate-300 space-y-0.5">
                {artifacts.files.map((f) => (
                  <li key={f}>{f}</li>
                ))}
              </ul>
              {!isLite && (
                <p className="text-[11px] text-slate-500">
                  A release binary uses the board profile defaults; your Studio pin and hardware choices need the cloud build
                  above (or the same values set later in Web Config &gt; DIY Hardware).
                </p>
              )}
            </div>

            {/* RTK Lite: run-time configuration */}
            {isLite && (
              <div className="bg-amber-950/20 p-4 rounded-lg border border-amber-800/50 space-y-2 text-xs">
                <div className="flex flex-wrap items-center justify-between gap-2">
                  <h4 className="font-semibold text-amber-200 flex items-center gap-2">
                    <Terminal className="w-4 h-4 text-amber-400" />
                    RTK Lite configuration (AT commands, docs/RTK_LITE.md)
                  </h4>
                  <button
                    onClick={() => {
                      navigator.clipboard.writeText(liteAt.join('\n'));
                      setCopiedAt(true);
                      setTimeout(() => setCopiedAt(false), 2000);
                    }}
                    className="px-3 py-1 bg-slate-800 hover:bg-slate-700 text-slate-200 rounded border border-slate-700 font-semibold flex items-center gap-1.5"
                  >
                    {copiedAt ? <Check className="w-3.5 h-3.5 text-emerald-400" /> : <Copy className="w-3.5 h-3.5" />}
                    {copiedAt ? 'Copied' : 'Copy commands'}
                  </button>
                </div>
                <p className="text-[11px] text-slate-400">
                  Open the USB serial port (any baud) or connect a BLE terminal to "RTK Lite XXXX", wait 1 s, type{' '}
                  <code className="text-amber-300">$$$</code> (answer OK), then send:
                </p>
                <pre className="p-3 bg-slate-950 border border-slate-800 rounded font-mono text-[11px] text-amber-200 overflow-x-auto">
                  {liteAt.join('\n')}
                </pre>
              </div>
            )}

            {/* Live Progress / Status View */}
            {runStatus.status !== 'idle' && (
              <div className="bg-slate-950 p-4 rounded-lg border border-slate-800 space-y-3">
                <div className="flex items-center justify-between text-xs">
                  <div className="flex items-center gap-2">
                    {runStatus.status === 'completed' && <CheckCircle2 className="w-4 h-4 text-emerald-400" />}
                    {runStatus.status === 'failure' && <AlertCircle className="w-4 h-4 text-red-400" />}
                    {(runStatus.status === 'in_progress' || runStatus.status === 'queued' || runStatus.status === 'dispatching') && (
                      <RefreshCw className="w-4 h-4 text-cyan-400 animate-spin" />
                    )}
                    <span className="font-semibold text-white">Status: {runStatus.message}</span>
                  </div>

                  <div className="flex items-center gap-3">
                    <span className="text-slate-400 flex items-center gap-1">
                      <Clock className="w-3.5 h-3.5" />
                      {runStatus.elapsedSeconds}s elapsed
                    </span>
                    {runStatus.html_url && (
                      <a
                        href={runStatus.html_url}
                        target="_blank"
                        rel="noopener noreferrer"
                        className="text-cyan-400 hover:underline flex items-center gap-1 font-semibold"
                      >
                        View Live GitHub Run Logs <ExternalLink className="w-3 h-3" />
                      </a>
                    )}
                  </div>
                </div>

                {/* Progress bar */}
                <div className="w-full bg-slate-900 rounded-full h-2 overflow-hidden border border-slate-800">
                  <div
                    className={`h-full transition-all duration-500 ${
                      runStatus.status === 'completed'
                        ? 'bg-emerald-500 w-full'
                        : runStatus.status === 'failure'
                        ? 'bg-red-500 w-full'
                        : 'bg-cyan-500 animate-pulse'
                    }`}
                    style={{
                      width:
                        runStatus.status === 'completed'
                          ? '100%'
                          : runStatus.status === 'in_progress'
                          ? `${Math.min(95, 20 + runStatus.elapsedSeconds * 1.5)}%`
                          : '15%',
                    }}
                  />
                </div>

                {/* Successful build artifact download */}
                {runStatus.status === 'completed' && (
                  <div className="p-3 bg-emerald-950/40 border border-emerald-500/30 rounded-lg flex flex-wrap items-center justify-between gap-3 text-xs">
                    <div>
                      <h5 className="font-bold text-emerald-300">Firmware Build Succeeded!</h5>
                      <p className="text-slate-300 text-[11px] mt-0.5">
                        Download the ZIP artifact ({artifacts.files[0]?.split(' ')[0] ?? 'firmware'}) and flash it.
                      </p>
                    </div>

                    <div className="flex items-center gap-2">
                      <a
                        href={runStatus.artifactsUrl || runStatus.html_url}
                        target="_blank"
                        rel="noopener noreferrer"
                        className="px-3.5 py-1.5 bg-emerald-600 hover:bg-emerald-500 text-white font-semibold rounded-md shadow transition flex items-center gap-1.5"
                      >
                        <Download className="w-3.5 h-3.5" />
                        <span>Download Artifact (.zip) on GitHub</span>
                      </a>
                      <button
                        onClick={() => setActiveTab('web_serial')}
                        className="px-3 py-1.5 bg-slate-800 hover:bg-slate-700 text-slate-200 font-semibold rounded-md border border-slate-700 transition flex items-center gap-1"
                      >
                        <Usb className="w-3.5 h-3.5 text-cyan-400" />
                        <span>{flashMethod === 'esptool' ? 'Flash via Web Serial' : 'Flashing instructions'}</span>
                      </button>
                    </div>
                  </div>
                )}
              </div>
            )}
          </div>
        )}

        {/* TAB 2: GITHUB DIRECT (NO TOKEN) */}
        {activeTab === 'github_direct' && (
          <div className="space-y-4">
            <div className="bg-slate-950 p-5 rounded-lg border border-slate-800 space-y-4">
              <div className="flex items-start justify-between gap-4">
                <div>
                  <h4 className="text-sm font-semibold text-white">
                    Zero-Token Direct GitHub Actions Trigger
                  </h4>
                  <p className="text-xs text-slate-400 mt-1 leading-relaxed">
                    If you do not want to create or paste an API token, you can run the compiler directly from GitHub's UI in your browser with 1 click!
                  </p>
                </div>

                <a
                  href={`https://github.com/${repo}/actions/workflows/compile_firmware.yml`}
                  target="_blank"
                  rel="noopener noreferrer"
                  className="px-4 py-2 bg-gradient-to-r from-blue-600 to-indigo-600 hover:from-blue-500 hover:to-indigo-500 text-white rounded-lg text-xs font-bold shadow transition flex items-center gap-1.5 whitespace-nowrap"
                >
                  <ExternalLink className="w-3.5 h-3.5" />
                  <span>Open GitHub Actions Page</span>
                </a>
              </div>

              {/* Instructions steps */}
              <div className="grid grid-cols-1 md:grid-cols-3 gap-3 text-xs pt-2">
                <div className="bg-slate-900 p-3.5 rounded-lg border border-slate-800 space-y-1.5">
                  <div className="w-6 h-6 rounded-full bg-cyan-500/20 text-cyan-400 flex items-center justify-center font-bold text-xs">
                    1
                  </div>
                  <h5 className="font-semibold text-white">Click Run Workflow</h5>
                  <p className="text-slate-400 text-[11px] leading-relaxed">
                    On GitHub's Actions page, look for the blue <strong>"Run workflow"</strong> dropdown button on the right.
                  </p>
                </div>

                <div className="bg-slate-900 p-3.5 rounded-lg border border-slate-800 space-y-1.5">
                  <div className="w-6 h-6 rounded-full bg-cyan-500/20 text-cyan-400 flex items-center justify-center font-bold text-xs">
                    2
                  </div>
                  <h5 className="font-semibold text-white">Select Your Options</h5>
                  <p className="text-slate-400 text-[11px] leading-relaxed">
                    Board ID: <code className="text-cyan-400">{target}</code> ({FIRMWARE_TIER_LABEL[tier]}), Mode:{' '}
                    <code className="text-amber-400">{config.deviceRole === 'base' ? 'base_station' : 'rover'}</code>.
                  </p>
                </div>

                <div className="bg-slate-900 p-3.5 rounded-lg border border-slate-800 space-y-1.5">
                  <div className="w-6 h-6 rounded-full bg-cyan-500/20 text-cyan-400 flex items-center justify-center font-bold text-xs">
                    3
                  </div>
                  <h5 className="font-semibold text-white">Download Zip Artifact</h5>
                  <p className="text-slate-400 text-[11px] leading-relaxed">
                    When the run finishes, the artifact holds <code className="text-emerald-400">{artifacts.files[0]?.split(' ')[0]}</code>{' '}
                    ready to flash.
                  </p>
                </div>
              </div>

              {/* Copy prepared parameters */}
              <div className="bg-slate-900/80 p-3.5 rounded-lg border border-slate-800 flex items-center justify-between text-xs">
                <div>
                  <span className="font-semibold text-slate-200">Copy Prepared Parameters</span>
                  <p className="text-[11px] text-slate-400">
                    Includes your exact pin allocation & config macros formatted for the workflow input.
                  </p>
                </div>
                <button
                  onClick={handleCopyInputs}
                  className="px-3.5 py-1.5 bg-slate-800 hover:bg-slate-700 text-slate-200 text-xs font-semibold rounded-md border border-slate-700 transition flex items-center gap-1.5"
                >
                  {copiedInputs ? <Check className="w-3.5 h-3.5 text-emerald-400" /> : <Copy className="w-3.5 h-3.5" />}
                  {copiedInputs ? 'Copied to Clipboard' : 'Copy Parameters'}
                </button>
              </div>
            </div>
          </div>
        )}

        {/* TAB 3: FLASHING. RP2040 / RP2350 (UF2 drag and drop) and nRF52840 (UF2 / DFU) are not flashed over Web Serial */}
        {activeTab === 'web_serial' && flashMethod !== 'esptool' && (
          <div className="space-y-4">
            <div className="bg-slate-950 p-4 rounded-lg border border-slate-800 space-y-3 text-xs">
              <h4 className="text-sm font-semibold text-white flex items-center gap-2">
                <Usb className="w-4 h-4 text-cyan-400" />
                {flashMethod === 'uf2'
                  ? `Flash ${selectedBoard.name} by drag and drop (UF2)`
                  : `Flash ${selectedBoard.name} (UF2 bootloader or DFU)`}
              </h4>
              <p className="text-slate-400">
                This board is not an ESP32, so the esptool Web Serial flasher does not apply. Use the{' '}
                <code className="text-amber-300">.uf2</code> from the release or build ({artifacts.folder}):
              </p>
              {flashMethod === 'uf2' ? (
                <ol className="list-decimal list-inside space-y-1.5 text-slate-300">
                  <li>
                    Hold <strong>BOOTSEL</strong> and plug the board into USB. A drive named{' '}
                    <code className="text-cyan-300">{fwBoard?.chip === 'rp2350' ? 'RP2350' : 'RPI-RP2'}</code> appears.
                  </li>
                  <li>
                    Copy <code className="text-emerald-300">RTK_Lite_{target}_v*.uf2</code> onto the drive. The board reboots into RTK
                    Lite when the copy finishes.
                  </li>
                  <li>
                    Later updates: a button set to function 9 (firmware update) or{' '}
                    <code className="text-cyan-300">arduino-cli upload</code> (1200-baud touch) instead of BOOTSEL.
                  </li>
                </ol>
              ) : (
                <ol className="list-decimal list-inside space-y-1.5 text-slate-300">
                  <li>
                    Double-tap <strong>RESET</strong>: the UF2 bootloader drive appears. Copy{' '}
                    <code className="text-emerald-300">RTK_Lite_{target}_v*.uf2</code> onto it.
                  </li>
                  <li>
                    Or over USB serial:{' '}
                    <code className="text-cyan-300">
                      adafruit-nrfutil dfu serial -pkg RTK_Lite_{target}_v*.zip -p &lt;port&gt; -b 115200 --singlebank
                    </code>
                  </li>
                  <li>
                    Or over the air: send <code className="text-emerald-300">RTK_Lite_{target}_v*.zip</code> with nRF Connect or Bluefruit
                    Connect (BLE DFU service). The image is for the S140 6.1.1 SoftDevice of the T-Echo bootloader.
                  </li>
                </ol>
              )}
              <p className="text-[11px] text-slate-500">
                Then configure the board with the AT commands from the cloud build tab (docs/RTK_LITE.md, "First start").
              </p>
            </div>
          </div>
        )}

        {/* TAB 3: WEB SERIAL FLASHER (ESP32 family, esptool-js) */}
        {activeTab === 'web_serial' && flashMethod === 'esptool' && (
          <div className="space-y-4">
            <div className="bg-slate-950 p-4 rounded-lg border border-slate-800 space-y-3">
              <div className="flex items-center justify-between">
                <div>
                  <h4 className="text-sm font-semibold text-white flex items-center gap-2">
                    <Usb className="w-4 h-4 text-cyan-400" />
                    In-Browser Web Serial Flasher (Chrome / Edge / Opera)
                  </h4>
                  <p className="text-xs text-slate-400 mt-0.5">
                    Flash your compiled firmware directly into the {esp.name.toUpperCase()} via USB without installing Arduino or
                    Python tools. File: <code className="text-emerald-300">{artifacts.files[0]?.split(' ')[0]}</code> at 0x0
                    {esp.bootloader === '0x0' ? ' (bootloader also at 0x0 on this chip)' : ''}.
                  </p>
                </div>

                {!serialSupported && (
                  <span className="px-2.5 py-1 bg-amber-500/10 text-amber-400 border border-amber-500/30 rounded text-[11px] font-semibold">
                    Web Serial not supported in this browser
                  </span>
                )}
              </div>

              <div className="grid grid-cols-1 md:grid-cols-3 gap-3 pt-2">
                {/* Choose file */}
                <div className="bg-slate-900 p-3 rounded-md border border-slate-800 space-y-1.5 text-xs">
                  <label className="font-semibold text-slate-300 block">Select .bin Firmware File</label>
                  <input
                    type="file"
                    accept=".bin"
                    onChange={(e) => {
                      if (e.target.files && e.target.files[0]) {
                        setSelectedBinFile(e.target.files[0]);
                      }
                    }}
                    className="w-full text-slate-400 text-xs file:mr-2 file:py-1 file:px-2.5 file:rounded file:border-0 file:text-xs file:font-semibold file:bg-cyan-600 file:text-white hover:file:bg-cyan-500 cursor-pointer"
                  />
                  {selectedBinFile && (
                    <p className="text-[11px] text-emerald-400 font-mono">
                      {selectedBinFile.name} ({(selectedBinFile.size / 1024).toFixed(1)} KB)
                    </p>
                  )}
                </div>

                {/* Offset */}
                <div className="bg-slate-900 p-3 rounded-md border border-slate-800 space-y-1.5 text-xs">
                  <label className="font-semibold text-slate-300 block">Flash Address Offset</label>
                  <select
                    value={flashOffset}
                    onChange={(e) => setFlashOffset(e.target.value)}
                    className="w-full bg-slate-950 border border-slate-700 rounded px-2.5 py-1.5 text-white font-mono text-xs focus:border-cyan-500 focus:outline-none"
                  >
                    <option value="0x0000">0x0000 (Merged All-in-One Binary - Recommended)</option>
                    <option value="0x10000">0x10000 (Application Binary Only)</option>
                    {esp.bootloader !== '0x0' && <option value={esp.bootloader}>{esp.bootloader} ({esp.name} bootloader)</option>}
                    <option value="0x8000">0x8000 (Partitions Table)</option>
                  </select>
                </div>

                {/* Baud Rate */}
                <div className="bg-slate-900 p-3 rounded-md border border-slate-800 space-y-1.5 text-xs">
                  <label className="font-semibold text-slate-300 block">Baud Rate</label>
                  <select
                    value={flashBaud}
                    onChange={(e) => setFlashBaud(Number(e.target.value))}
                    className="w-full bg-slate-950 border border-slate-700 rounded px-2.5 py-1.5 text-white font-mono text-xs focus:border-cyan-500 focus:outline-none"
                  >
                    <option value={921600}>921600 (High Speed - Recommended)</option>
                    <option value={460800}>460800 (Medium Speed)</option>
                    <option value={115200}>115200 (Safe Fallback)</option>
                  </select>
                </div>
              </div>

              {/* Flash Button */}
              <div className="pt-2 flex items-center justify-between">
                <p className="text-[11px] text-slate-400">
                  Tip: Hold <strong>BOOT</strong> button on ESP32 while plugging in if device doesn't auto-reset.
                </p>

                <button
                  onClick={handleConnectAndFlash}
                  disabled={!serialSupported || flashStatus === 'connecting' || flashStatus === 'flashing' || !selectedBinFile}
                  className="px-5 py-2 bg-gradient-to-r from-emerald-600 to-teal-600 hover:from-emerald-500 hover:to-teal-500 disabled:opacity-50 text-white rounded-lg text-xs font-bold shadow transition flex items-center gap-2"
                >
                  <Usb className="w-3.5 h-3.5" />
                  <span>
                    {flashStatus === 'connecting'
                      ? 'Connecting...'
                      : flashStatus === 'flashing'
                      ? `Flashing (${flashProgress}%)...`
                      : 'Connect Port & Flash Device'}
                  </span>
                </button>
              </div>

              {/* Progress bar */}
              {flashStatus !== 'idle' && (
                <div className="w-full bg-slate-900 rounded-full h-2 overflow-hidden border border-slate-800">
                  <div
                    className={`h-full transition-all duration-300 ${
                      flashStatus === 'done'
                        ? 'bg-emerald-500'
                        : flashStatus === 'error'
                        ? 'bg-red-500'
                        : 'bg-teal-400'
                    }`}
                    style={{ width: `${flashProgress}%` }}
                  />
                </div>
              )}

              {/* Terminal Logs */}
              {flashLogs.length > 0 && (
                <div className="bg-slate-950 border border-slate-800 rounded-md p-3 font-mono text-[11px] text-slate-300 max-h-48 overflow-y-auto space-y-1">
                  {flashLogs.map((log, i) => (
                    <div
                      key={i}
                      className={
                        log.includes('[ERROR]')
                          ? 'text-red-400 font-bold'
                          : log.includes('[OK]') || log.includes('[SUCCESS]')
                          ? 'text-emerald-400 font-semibold'
                          : log.includes('[FLASH]')
                          ? 'text-cyan-400'
                          : 'text-slate-300'
                      }
                    >
                      {log}
                    </div>
                  ))}
                  <div ref={terminalBottomRef} />
                </div>
              )}
            </div>
          </div>
        )}

        {/* TAB 4: WORKFLOW YAML BLUEPRINT */}
        {activeTab === 'workflow_yaml' && (
          <div className="space-y-3">
            <div className="flex items-center justify-between text-xs">
              <span className="font-semibold text-slate-300 flex items-center gap-1.5">
                <FileCode className="w-4 h-4 text-cyan-400" />
                .github/workflows/compile_firmware.yml
              </span>
              <button
                onClick={() => {
                  navigator.clipboard.writeText(workflowYamlContent);
                  setCopiedYaml(true);
                  setTimeout(() => setCopiedYaml(false), 2000);
                }}
                className="px-3 py-1.5 bg-slate-800 hover:bg-slate-700 text-slate-200 rounded font-semibold transition flex items-center gap-1.5"
              >
                {copiedYaml ? <Check className="w-3.5 h-3.5 text-emerald-400" /> : <Copy className="w-3.5 h-3.5" />}
                {copiedYaml ? 'Copied' : 'Copy Workflow YAML'}
              </button>
            </div>

            <pre className="p-4 bg-slate-950 border border-slate-800 rounded-lg text-slate-300 font-mono text-xs overflow-x-auto max-h-80 leading-relaxed">
              <code>{workflowYamlContent}</code>
            </pre>
          </div>
        )}
      </div>
    </div>
  );
};
