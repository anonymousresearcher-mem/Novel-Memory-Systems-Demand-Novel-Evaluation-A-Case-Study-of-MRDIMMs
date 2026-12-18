#!/usr/bin/env bash
# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

# Measure full bandwidth-latency curves with the Mess benchmark.
set -euo pipefail

usage() {
    cat <<EOF
Usage: $(basename "$0") [--random | --flex] [--power] [--cpu=<cpu>]

Measure bandwidth-latency curves with Mess (sequential traffic by default).

  --random     random traffic curves
  --flex       mixed sequential/random curves
  --power      also measure power
  --cpu=<cpu>  also save the curves for prediction, with the CPU
               configuration prediction/systems/<cpu>.json
  -h, --help   show this help

Results are saved in characterization/results/<system>_<curves>/,
where <system> is the CPU and memory detected by Mess.
With --cpu, PROFET curves are saved in prediction/curves/<system>_<curves>.json.
EOF
}

MODE=multiseq
POWER=""
CPU=""
for arg in "$@"; do
    case "$arg" in
        --random)  MODE=random ;;
        --flex)    MODE=flex ;;
        --power)   POWER=--power ;;
        --cpu=*)   CPU="$(basename "${arg#--cpu=}" .json)" ;;
        -h|--help) usage; exit 0 ;;
        *)         echo "Unknown option: $arg" >&2; usage >&2; exit 1 ;;
    esac
done

CHAR_DIR="$(cd "$(dirname "$0")/.." && pwd)"
MESS_DIR="$CHAR_DIR/Mess"
CPU_JSON="$CHAR_DIR/../prediction/systems/$CPU.json"
if [ -n "$CPU" ] && [ ! -f "$CPU_JSON" ]; then
    echo "No CPU configuration prediction/systems/$CPU.json" >&2
    exit 1
fi

# Build Mess and kernels once
if [ ! -x "$MESS_DIR/build/bin/mess" ]; then
    make -C "$MESS_DIR"
fi
if [ ! -x "$MESS_DIR/build/bin/ptr_chase" ] || [ ! -x "$MESS_DIR/build/bin/traffic_gen_multiseq.x" ]; then
    make -C "$MESS_DIR" install
fi

cd "$MESS_DIR"

# Name results after the system detected by Mess, e.g. intel_xeon_platinum_8568cxl_ddr5_4800_8ch_multiseq
SYSTEM="$(./build/bin/mess --dry-run | "$CHAR_DIR/scripts/system_name.sh")"
[ -n "$SYSTEM" ] || { echo "Could not detect system name from 'mess --dry-run'." >&2; exit 1; }
RESULTS="$CHAR_DIR/results/${SYSTEM}_$MODE"

./build/bin/mess --folder="$RESULTS" "--$MODE" $POWER

# Curves for performance prediction (PROFET format, in CPU cycles)
if [ "$MODE" != flex ] && [ -n "$CPU" ]; then
    "$CHAR_DIR/../prediction/scripts/make_curves.sh" "$RESULTS" "$CPU"
elif [ "$MODE" = flex ] && [ -n "$CPU" ]; then
    echo "Flex curves are not supported for prediction, --cpu ignored."
elif [ "$MODE" != flex ]; then
    echo "To predict with these curves: prediction/scripts/make_curves.sh $RESULTS <cpu>"
fi
