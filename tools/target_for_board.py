#!/usr/bin/env python3
"""Print a tools/targets.txt line for any board in tools/boards.json (used by the Studio cloud compiler).
Boards that already have a CI target get that line. Others get a line built from their chip and flash size,
with the board's own -DBOARD_ID_<ID> macro so Board_Profiles.h picks its pin defaults."""
import json, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
board_id = sys.argv[1] if len(sys.argv) > 1 else ""
requested = board_id
data = json.load(open(os.path.join(ROOT, "tools", "boards.json")))
for b in data["boards"]:
    if board_id in b.get("studioIds", []):
        board_id = b["id"]  # Studio id -> firmware board id
lines = [l.rstrip("\n") for l in open(os.path.join(ROOT, "tools", "targets.txt")) if l.strip() and not l.startswith("#")]
for l in lines:
    if l.split("|")[0] == board_id:
        print(requested + l[len(board_id):])  # keep the requested name for the output folder
        sys.exit(0)
board = next((b for b in data["boards"] if b["id"] == board_id), None)
if board is None:
    why = next((u["reason"] for u in data["unsupported_by_firmware"] if u["id"] == board_id), "unknown board id")
    sys.stderr.write(f"Board '{board_id}' cannot run this firmware: {why}\n")
    sys.exit(2)
small = "-DDISABLE_ETHERNET -DDISABLE_CELLULAR -DDISABLE_MOSAICX5 -DDISABLE_LORA -DDISABLE_BQ40Z50 -DDISABLE_MP2762A_CHARGER"
macro = "-DBOARD_ID_" + re.sub(r"[^A-Z0-9]", "_", board_id.upper())
flash = board["flashMB"]
if board["chip"] == "esp32s3":
    psram = "opi" if board["psramMB"] >= 8 else ("enabled" if board["psramMB"] > 0 else "disabled")
    fqbn = f"esp32:esp32:esp32s3:DebugLevel=DEBUGLEVEL,PSRAM={psram},FlashSize={min(flash,16)}M,CDCOnBoot=default"
else:
    psram = "enabled" if board["psramMB"] > 0 else "disabled"
    fqbn = f"esp32:esp32:esp32:DebugLevel=DEBUGLEVEL,PSRAM={psram},FlashSize={min(flash,16)}M"
if flash >= 16:
    part, size, defines = "RTKEverywhere", 4055040, macro
elif flash >= 8:
    part, size, defines = "RTKEverywhere_8MB", 4055040, f"{macro} {small}"
else:
    part, size, defines = "RTKEverywhere_4MB", 3866624, f"{macro} {small}"
print(f"{requested}|{fqbn}|{part}|{size}|{defines}|{board['name']}")
