#!/usr/bin/env bash
# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

# Profile an application's memory bandwidth with perf, to plot it on the Mess curves.
set -euo pipefail

usage() {
    cat <<EOF
Usage: $(basename "$0") [--name=<name>] <app> [app args...]

Profile the memory bandwidth of <app> with perf (sampled every 50 ms).
Memory counters are detected automatically by Mess.

  --name=<name>  trace name (default: the app file name)
  -h, --help     show this help

Traces are saved in profiling/traces/MyBenchmarks/<system>/<app>.csv
(raw perf output in profiling/traces/MyBenchmarks/<system>/raw/), and for
prediction in prediction/traces/MyBenchmarks/<system>/<app>/.
EOF
}

if [ $# -eq 0 ]; then usage >&2; exit 1; fi
case "$1" in -h|--help) usage; exit 0 ;; esac
NAME=""
case "$1" in --name=*) NAME="${1#--name=}"; shift ;; esac
if [ $# -eq 0 ]; then usage >&2; exit 1; fi

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
MESS_DIR="$ROOT/characterization/Mess"

# Build Mess once (--dry-run only needs the mess binary)
if [ ! -x "$MESS_DIR/build/bin/mess" ]; then
    make -C "$MESS_DIR"
fi

# Memory read/write counters for this platform
DRY_RUN="$(cd "$MESS_DIR" && ./build/bin/mess --dry-run --measurer=perf)"
RD="$(awk -F': ' '/Read Events:/ {print $2; exit}' <<< "$DRY_RUN")"
WR="$(awk -F': ' '/Write Events:/ {print $2; exit}' <<< "$DRY_RUN")"
if [ -z "$RD" ] || [ -z "$WR" ]; then
    echo "No memory bandwidth counters found by 'mess --dry-run'." >&2
    exit 1
fi

# Save per system (CPU and memory detected by Mess) under MyBenchmarks
SYSTEM="$("$ROOT/characterization/scripts/system_name.sh" <<< "$DRY_RUN")"
TRACES="$ROOT/profiling/traces/MyBenchmarks/$SYSTEM"
APP="${NAME:-$(basename -- "$1")}"
RAW="$TRACES/raw/$APP.perf.csv"
OUT="$TRACES/$APP.csv"
PROFET_OUT="$ROOT/prediction/traces/MyBenchmarks/$SYSTEM/$APP"

mkdir -p "$TRACES/raw"
perf stat -x, -I 50 -a --per-socket -o "$RAW" \
    -e "{r0c0,r03c,ref-cycles,msr/tsc/},r412e,{$RD,$WR}" -- "$@"

# Convert to the format of the Mess plotting tools
"$ROOT/profiling/scripts/perf_to_mess.sh" "$RAW" "$RD" "$WR" > "$OUT"
echo "Trace saved to $OUT"

# Convert to the PROFET trace format for performance prediction
"$ROOT/prediction/scripts/perf_to_profet.sh" "$RAW" "$RD" "$WR" "$PROFET_OUT"
echo "Prediction trace saved to $PROFET_OUT"
