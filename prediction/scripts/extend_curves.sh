#!/usr/bin/env bash
# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

# Make a copy of a Mess curves folder with the bandwidth increased by a % (latencies are kept).
#
# Usage: extend_curves.sh <curves folder> <bw increase %>
#   e.g. extend_curves.sh characterization/results/intel_xeon_6980p_ddr5_8800_12ch_multiseq 45.4545
set -euo pipefail

case "${1:-}" in -h|--help) sed -n '12,14s/^# //p' "$0"; exit 0 ;; esac
if [ $# -ne 2 ]; then
    sed -n '12,14s/^# //p' "$0" >&2
    exit 1
fi

SRC="${1%/}"
PCT="$2"
DST="${SRC}_bw+${PCT}"
[ -n "$(find "$SRC" -name plotter.txt -print -quit 2>/dev/null || true)" ] || { echo "No Mess curves (plotter.txt) in $SRC" >&2; exit 1; }
[[ "$PCT" =~ ^[0-9]+([.][0-9]+)?$ ]] || { echo "Bandwidth increase must be a number (%): $PCT" >&2; exit 1; }
[ ! -e "$DST" ] || { echo "$DST already exists" >&2; exit 1; }

cp -r "$SRC" "$DST"
python3 - "$DST" "$PCT" <<'EOF'
import pathlib, re, sys

dst, pct = sys.argv[1:]
scale = 1 + float(pct) / 100

def scale_count(m):
    return f'{m[1]}{round(int(m[2]) * scale)}{m[3]}'

for f in pathlib.Path(dst).rglob('bw/*.txt'):
    f.write_text(re.sub(r'^(.*?\s)(\d+)(\s+\S*cas_count\S*)$', scale_count, f.read_text(), flags=re.M))

for f in pathlib.Path(dst).rglob('plotter.txt'):
    f.write_text(re.sub(r'^MEM_FREQ=([0-9.]+)', lambda m: f'MEM_FREQ={float(m[1]) * scale:g}', f.read_text(), flags=re.M))

print(f'Curves with bandwidth +{pct}% saved to {dst}')
EOF
