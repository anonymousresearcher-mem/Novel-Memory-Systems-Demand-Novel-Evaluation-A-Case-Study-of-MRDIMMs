#!/usr/bin/env bash
# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

# Convert a 'perf stat -x, -I ... --per-socket' CSV to the Mess profiler format
# (Timestamp(s),Bandwidth(GB/s),ReadBytes,WriteBytes), one row per socket and interval.
# Usage: perf_to_mess.sh <perf.csv> <read events> <write events> (events comma separated)
set -euo pipefail

case "${1:-}" in -h|--help) sed -n '12s/^# //p' "$0"; exit 0 ;; esac
if [ $# -ne 3 ]; then
    sed -n '12s/^# //p' "$0" >&2
    exit 1
fi

awk -F, -v rd_events="$2" -v wr_events="$3" '
    BEGIN {
        n = split(rd_events, e, ","); for (i = 1; i <= n; i++) is_rd[e[i]] = 1
        n = split(wr_events, e, ","); for (i = 1; i <= n; i++) is_wr[e[i]] = 1
    }
    /^#/ || NF < 6 || $4 !~ /^[0-9.]+$/ { next }
    !($6 in is_rd) && !($6 in is_wr) { next }
    {
        if (!($1 in prev)) { prev[$1] = last; last = $1 }
        key = $1 SUBSEP $2
        if (!(key in seen)) { seen[key] = 1; keys[++k] = key }
        if ($6 in is_wr) wr[key] += $4 * 64; else rd[key] += $4 * 64
    }
    END {
        print "Timestamp(s),Bandwidth(GB/s),ReadBytes,WriteBytes"
        for (i = 1; i <= k; i++) {
            split(keys[i], t, SUBSEP)
            dt = t[1] - prev[t[1]]
            printf "%s,%.3f,%.0f,%.0f\n", t[1], (rd[keys[i]] + wr[keys[i]]) / dt / 1e9, rd[keys[i]], wr[keys[i]]
        }
    }' "$1"
