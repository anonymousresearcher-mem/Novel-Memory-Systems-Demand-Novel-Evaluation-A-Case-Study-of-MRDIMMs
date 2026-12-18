#!/usr/bin/env bash
# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

# Build the PROFET curves JSON (MB/s, CPU cycles) from a Mess curves folder.
#
# Usage: make_curves.sh [--scale-to <MT/s>] <curves folder> <cpu>
#   e.g. make_curves.sh characterization/results/intel_xeon_6980p_ddr5_8800_12ch_multiseq graniterapids
#   <cpu> is a CPU configuration in prediction/systems/<cpu>.json (its Frequency converts ns to cycles).
#   --scale-to projects the bandwidth to another memory speed (latencies are kept)
#   and replaces the memory speed in the output filename (or appends _<MT/s>).
set -euo pipefail

case "${1:-}" in -h|--help) sed -n '12,16s/^# //p' "$0"; exit 0 ;; esac
SCALE_TO=""
if [ "${1:-}" = "--scale-to" ]; then
    [[ "${2:-}" =~ ^[0-9]+([.][0-9]+)?$ ]] || { echo "Target speed must be a number (MT/s): ${2:-}" >&2; exit 1; }
    SCALE_TO="$2"
    shift 2
fi
if [ $# -ne 2 ] || [[ "$1" == -* ]]; then
    sed -n '12,16s/^# //p' "$0" >&2
    exit 1
fi

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
MESS_UTILS="$ROOT/characterization/Mess/utils"
CPU="$ROOT/prediction/systems/$(basename "${2%.json}").json"
PLOTTER_TXT="$(find "$1" -name plotter.txt -print -quit 2>/dev/null || true)"
[ -n "$PLOTTER_TXT" ] || { echo "No Mess curves (plotter.txt) in $1" >&2; exit 1; }
CURVES="$(dirname "$PLOTTER_TXT")"
OUT_NAME="$(basename "${1%/}")"
if [ -n "$SCALE_TO" ]; then
    MEM_FREQ="$(sed -n 's/^MEM_FREQ=\([0-9.]*\).*/\1/p' "$PLOTTER_TXT" | head -n1)"
    if [ -n "$MEM_FREQ" ] && [[ "$OUT_NAME" == *"_${MEM_FREQ}_"* ]]; then
        OUT_NAME="${OUT_NAME/_${MEM_FREQ}_/_${SCALE_TO}_}"
    else
        OUT_NAME="${OUT_NAME}_${SCALE_TO}"
    fi
fi
OUT="$ROOT/prediction/curves/${OUT_NAME}.json"
[ -f "$CPU" ] || { echo "No CPU configuration $CPU (available: $(cd "$ROOT/prediction/systems" && ls *.json | sed 's/\.json$//' | tr '\n' ' '))" >&2; exit 1; }

# The Mess plotter writes into the folder, so run it on a copy
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
cp -r "$CURVES" "$WORK/curves"
(cd "$MESS_UTILS" && python3 plotter.py "$WORK/curves" > "$WORK/log" 2>&1) || { cat "$WORK/log" >&2; exit 1; }

mkdir -p "$(dirname "$OUT")"
python3 - "$WORK/curves" "$CPU" "$OUT" "$MESS_UTILS" "$SCALE_TO" <<'PY'
import contextlib, io, json, re, sys

results, cpu_json, out, mess_utils, scale_to = sys.argv[1:]
curves = json.load(open(f'{results}/processed/memory_curves.json'))
curves = curves.get('curves', curves)
ghz = json.load(open(cpu_json))['Frequency']

# The Mess plotter only keeps curves with >= ~50% reads. Write-heavy traffic is only measured
# near saturation (write-allocate evasion), so add 0-45% read curves (5% steps): the low-load
# part of the lowest-read curve followed by the measured points of that read ratio
sys.path.insert(0, mess_utils)
import plotter
with contextlib.redirect_stdout(io.StringIO()):
    df_bw, df_lat, _ = plotter.process_data(results)
    means = plotter.calculate_mean_curves(df_bw, df_lat, 1., 'perread')
means = means.dropna(subset=['bandwidth_mean', 'latency_mean'])
lowest = min(curves, key=int)
for ratio in range(0, 50, 5):
    sel = means[(means['read_pct_rounded'] >= ratio - 2.5) & (means['read_pct_rounded'] < ratio + 2.5)]
    if len(sel) < 5:
        continue
    ramp = [p for p in curves[lowest] if p[0] < sel['bandwidth_mean'].min()]
    # PROFET expects the points in increasing bandwidth
    curves[str(ratio)] = sorted(ramp + sel[['bandwidth_mean', 'latency_mean']].values.tolist())

scale = 1.
if scale_to:
    mem_freq = float(re.search(r'^MEM_FREQ=([0-9.]+)', open(f'{results}/plotter.txt').read(), re.M)[1])
    scale = float(scale_to) / mem_freq

# GB/s -> MB/s, ns -> CPU cycles
curves = {r: [[bw * 1000. * scale, lat * ghz] for bw, lat in curves[r]] for r in sorted(curves, key=int)}
with open(out, 'w') as f:
    json.dump(curves, f, indent=1)
    f.write('\n')
print(f'{len(curves)} curves saved to {out}')
PY
