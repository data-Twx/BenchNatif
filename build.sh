#!/usr/bin/env bash
# Compile les benchmarks natifs BenchNatif.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN="$ROOT/bin"
mkdir -p "$BIN"

echo "[build] bench  (gcc -O3 -march=native -ffast-math -fopenmp)"
gcc -O3 -march=native -ffast-math -fopenmp "$ROOT/src/bench.c" -o "$BIN/bench"

echo "[build] randio (gcc -O2)"
gcc -O2 "$ROOT/src/randio.c" -o "$BIN/randio"

echo "[build] OK -> $BIN"
