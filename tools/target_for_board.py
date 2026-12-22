#!/usr/bin/env python3
"""Resolve a Studio / tools/boards.json board id to a build target. Prints "<tier> <target>":
  full <target>   RTK Everywhere, built with tools/build.sh (tools/targets.txt)
  lite <target>   RTK Lite, built with tools/build_lite.sh (tools/targets_lite.txt)
Accepts a firmware board id, a Studio id listed in studioIds, or "lite:<target>" to force RTK Lite
(esp32-devkitc has both). Used by .github/workflows/compile_firmware.yml (the Studio cloud compiler)."""
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def targets(name):
    return [l.split("|")[0] for l in open(os.path.join(ROOT, "tools", name)) if l.strip() and not l.startswith("#")]


req = sys.argv[1] if len(sys.argv) > 1 else ""
full, lite = targets("targets.txt"), targets("targets_lite.txt")
if req.startswith("lite:") and req[5:] in lite:
    print("lite", req[5:])
    sys.exit(0)
board_id = req
for b in json.load(open(os.path.join(ROOT, "tools", "boards.json")))["boards"]:
    if req in b.get("studioIds", []) or req == b["id"]:
        board_id = b["target"]
        break
if board_id in full:
    print("full", board_id)
elif board_id in lite:
    print("lite", board_id)
else:
    sys.stderr.write(f"Unknown board '{req}': not in tools/boards.json, tools/targets.txt or tools/targets_lite.txt\n")
    sys.exit(2)
