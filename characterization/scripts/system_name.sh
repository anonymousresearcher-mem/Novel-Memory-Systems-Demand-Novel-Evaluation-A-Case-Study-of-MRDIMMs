#!/usr/bin/env bash
# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

# Print a system name from 'mess --dry-run' output on stdin:
# CPU, memory type, speed and channels, e.g. intel_xeon_platinum_8568cxl_ddr5_4800_8ch
set -euo pipefail

if [ $# -gt 0 ] || [ -t 0 ]; then
    echo "Usage: mess --dry-run | $(basename "$0")" >&2
    case "${1:-}" in -h|--help) exit 0 ;; esac
    exit 1
fi

out="$(cat)"
cpu="$(sed -n '/CPU:/{s/.*CPU: *//; s/ *│.*//; s/([^)]*)//g; p; q;}' <<< "$out")"
type="$(sed -n '/^ *Type:/{s/.*Type: *//; s/ *[@(].*//; p; q;}' <<< "$out")"
speed="$(sed -n '/^ *Type:.*@/{s/.*@ *//; s/[^0-9].*//; p; q;}' <<< "$out")"
channels="$(sed -n '/^ *Channels:/{s/.*Channels: *//; s/[^0-9].*//; p; q;}' <<< "$out")"

echo "$cpu $type $speed ${channels:+${channels}ch}" \
    | tr '[:upper:] ' '[:lower:]_' | tr -cd 'a-z0-9_\n' | tr -s '_' | sed 's/^_//; s/_$//'
