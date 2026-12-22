#!/usr/bin/env bash
# Build and run the DIY tilt host tests with any C++17 compiler (g++, clang++, or zig c++).
set -euo pipefail
cd "$(dirname "$0")"
INC=../../Firmware/RTK_Everywhere/src/DiyTilt
CXX="${CXX:-}"
if [ -z "$CXX" ]; then
  if command -v g++ >/dev/null; then CXX=g++
  elif command -v clang++ >/dev/null; then CXX=clang++
  else CXX="python3 -m ziglang c++"; fi
fi
out="${TMPDIR:-/tmp}/diytilt_tests"; mkdir -p "$out"
for t in test_parsers test_nmea test_ekf; do
  $CXX -O2 -std=c++17 -Wall -I"$INC" "$t.cpp" -o "$out/$t"
  echo "--- $t"; "$out/$t" | tail -n 3
done
