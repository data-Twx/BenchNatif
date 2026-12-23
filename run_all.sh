#!/usr/bin/env bash
# Passe de benchmark "PC au repos" - outils 100% natifs (C compiles, 7z, dd, Mesa/Vulkan)
#
# Usage :
#   ./run_all.sh            # lance la passe si la machine est au repos
#   FORCE=1 ./run_all.sh    # lance meme si la machine est chargee
#
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN="$ROOT/bin"
RESULTS="$ROOT/results"
OUT="$RESULTS/resultats_repos.txt"
RAWDIR="$RESULTS/raw"
TESTFILE="${BENCH_TESTFILE:-$HOME/.cache/benchnatif_test_1g.bin}"
export DISPLAY="${DISPLAY:-:0}"

mkdir -p "$RESULTS" "$RAWDIR"
mkdir -p "$(dirname "$TESTFILE")"

# Compile si necessaire
if [ ! -x "$BIN/bench" ] || [ ! -x "$BIN/randio" ] || \
   [ "$ROOT/src/bench.c" -nt "$BIN/bench" ] || [ "$ROOT/src/randio.c" -nt "$BIN/randio" ]; then
    "$ROOT/build.sh" || { echo "Echec de la compilation."; exit 1; }
fi

cleanup() { rm -f "$TESTFILE"; }
trap cleanup EXIT

# --- 1. Verification que la machine est au repos ---
LOAD=$(awk '{print $1}' /proc/loadavg)
BUSY=$(ps -eo pcpu,comm --sort=-pcpu --no-headers | awk '$2 != "ps" && $2 != "awk" && $1 > 3.0 {printf "%s(%s%%) ", $2, $1}')
echo "Load average (1 min): $LOAD"
echo "Processus > 3% CPU: ${BUSY:-aucun}"
if [ "${FORCE:-0}" != "1" ] && awk -v l="$LOAD" 'BEGIN{exit !(l > 0.8)}'; then
    echo "=> Machine pas assez au repos. Ferme les applis ou relance avec FORCE=1."
    exit 1
fi
echo

# Infos machine (pour l'interface / l'historique)
{
    echo "=== Machine ==="
    echo "Date        : $(date '+%Y-%m-%d %H:%M:%S')"
    echo "Hostname    : $(hostname)"
    echo "OS          : $(. /etc/os-release 2>/dev/null && echo "$PRETTY_NAME")"
    echo "Kernel      : $(uname -r)"
    echo "CPU         : $(lscpu | awk -F: '/^Nom de modele|^Model name/ {gsub(/^ +/,"",$2); print $2; exit}')"
    echo "Threads     : $(nproc)"
    echo "Load au lancement : $LOAD"
    echo
} | tee "$OUT"

# --- 2. CPU + RAM (3 passes, meilleur score) ---
echo "=== CPU + RAM ===" | tee -a "$OUT"
for i in 1 2 3; do
    OMP_NUM_THREADS="$(nproc)" "$BIN/bench" > "$RAWDIR/_run${i}.txt"
done
python3 - "$RAWDIR" <<'PY' | tee -a "$OUT"
import sys, re
d = sys.argv[1]
runs = [open(f"{d}/_run{i}.txt").read() for i in (1,2,3)]
metrics = {}
for r in runs:
    for line in r.splitlines():
        m = re.match(r'(\S+):\s+([\d.]+)\s+(\S+)', line)
        if m:
            metrics.setdefault(m.group(1), []).append(float(m.group(2)))

def pick(prefix, multi=False):
    vals = []
    for k, v in metrics.items():
        if k.startswith(prefix):
            suffix = k[len(prefix):]
            is_single = suffix.startswith('1t')
            if multi != is_single:
                vals += v
    return vals

nt = None
for k in metrics:
    m = re.match(r'int_mix_(\d+)t', k)
    if m and m.group(1) != '1':
        nt = m.group(1)
nt = nt or 'tous'

rows = [
 ('Hash entier 1 thread (Gops/s)', pick('int_mix_'), False),
 (f'Hash entier {nt} threads (Gops/s)', pick('int_mix_', True), False),
 ('FP64 AVX2 FMA 1 thread (GFLOPS)', pick('fp64_fma_'), False),
 (f'FP64 AVX2 FMA {nt} threads (GFLOPS)', pick('fp64_fma_', True), False),
 ('Crible 100M (s, plus bas mieux)', metrics.get('sieve_100M', []), True),
 ('Copie RAM 1 thread (GB/s)', pick('mem_copy_'), False),
 (f'Copie RAM {nt} threads (GB/s)', pick('mem_copy_', True), False),
 (f'Triad RAM {nt} threads (GB/s)', pick('mem_triad_', True), False),
]
for lab, v, lower_better in rows:
    if not v: continue
    best = min(v) if lower_better else max(v)
    print(f"{lab:42s}: {best:.2f}   (3 passes: {', '.join(f'{x:.2f}' for x in v)})")
PY
echo

# --- 3. Disque NVMe ---
echo "=== SSD NVMe ===" | tee -a "$OUT"
sync
for i in 1 2 3; do
    dd if=/dev/zero of="$TESTFILE" bs=1M count=1024 oflag=direct 2>&1 | tail -n1 | sed "s/^/ecriture $i: /"
done | tee -a "$OUT"
for i in 1 2 3; do
    dd if="$TESTFILE" of=/dev/null bs=1M iflag=direct 2>&1 | tail -n1 | sed "s/^/lecture $i: /"
done | tee -a "$OUT"
"$BIN/randio" "$TESTFILE" r 5 | tee -a "$OUT"
"$BIN/randio" "$TESTFILE" w 5 | tee -a "$OUT"
sync
echo

# --- 4. 7-Zip ---
echo "=== 7-Zip ===" | tee -a "$OUT"
if command -v 7z >/dev/null; then
    7z b -mmt1 2>&1 | grep -E '^(Avr|Tot):' | sed 's/^/1 thread  /' | tee -a "$OUT"
    7z b 2>&1 | grep -E '^(Avr|Tot):' | sed 's/^/multi     /' | tee -a "$OUT"
else
    echo "7z absent - ignore" | tee -a "$OUT"
fi
echo

# --- 5. GPU (iGPU) ---
echo "=== GPU ===" | tee -a "$OUT"
if command -v glxgears >/dev/null; then
    timeout 12 env vblank_mode=0 glxgears 2>&1 | grep 'frames in' | tail -n 2 | sed 's/^/glxgears: /' | tee -a "$OUT"
else
    echo "glxgears absent - ignore" | tee -a "$OUT"
fi
if command -v vkcube >/dev/null; then
    for i in 1 2 3; do
        /usr/bin/time -f "vkcube run $i: %es" vkcube --c 1000 --present_mode 0 --width 1280 --height 720 2>&1 | tail -n1
    done | tee -a "$OUT"
else
    echo "vkcube absent - ignore" | tee -a "$OUT"
fi
echo

# --- 6. Temperatures / etat final ---
echo "=== Capteurs ===" | tee -a "$OUT"
if command -v sensors >/dev/null; then
    sensors 2>/dev/null | grep -E 'Tctl|edge|PPT' | tee -a "$OUT"
fi
echo
echo "Resultats sauvegardes dans $OUT"
