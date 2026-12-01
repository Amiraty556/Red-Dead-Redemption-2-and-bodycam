#!/usr/bin/env bash
# Build BodycamCounty.asi with MinGW-w64 and static MinHook.
# Static runtime so players need nothing extra; no Script Hook RDR2.
set -euo pipefail

CXX="${CXX:-$HOME/mingw64/bin/g++.exe}"
MINHOOK="${MINHOOK:-$HOME/minhook}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/build"
mkdir -p "$OUT"

"$CXX" -std=c++17 -O2 -g -shared \
  -static -static-libgcc -static-libstdc++ \
  -I"$MINHOOK/include" \
  "$ROOT/src/main.cpp" \
  "$MINHOOK/src/hook.c" "$MINHOOK/src/trampoline.c" "$MINHOOK/src/buffer.c" \
  "$MINHOOK/src/hde/hde64.c" \
  -o "$OUT/BodycamCounty.asi" \
  -lole32 -lpsapi

echo "built: $OUT/BodycamCounty.asi ($(stat -c %s "$OUT/BodycamCounty.asi") bytes)"
