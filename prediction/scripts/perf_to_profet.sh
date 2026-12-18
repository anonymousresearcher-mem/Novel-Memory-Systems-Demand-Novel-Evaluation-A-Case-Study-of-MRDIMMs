#!/usr/bin/env bash
# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

# Convert a 'perf stat -x, -I ... --per-socket' CSV to the PROFET trace format, one row per interval:
# bw.csv (read and write MB/s, averaged over sockets as the Mess curves are per socket),
# cycles.csv, instructions.csv and llc_misses.csv (per core, one column per socket),
# and timings.csv (first and last sample time).
# Usage: perf_to_profet.sh <perf.csv> <read events> <write events> <output folder> (events comma separated)
set -euo pipefail

case "${1:-}" in -h|--help) sed -n '14s/^# //p' "$0"; exit 0 ;; esac
if [ $# -ne 4 ]; then
    sed -n '14s/^# //p' "$0" >&2
    exit 1
fi

mkdir -p "$4"
awk -F, -v rd_events="$2" -v wr_events="$3" -v out="$4" '
    BEGIN {
        n = split(rd_events, e, ","); for (i = 1; i <= n; i++) is_rd[e[i]] = 1
        n = split(wr_events, e, ","); for (i = 1; i <= n; i++) is_wr[e[i]] = 1
        # Events measured by profile.sh: cycles, instructions retired and LLC misses
        core["r03c"] = "cycles"; core["r0c0"] = "instructions"; core["r412e"] = "llc_misses"
        name["cycles"] = "cycles"; name["instructions"] = "instructions"; name["llc_misses"] = "longest_lat_cache.miss"
    }
    /^#/ || NF < 6 { next }
    {
        t = $1; gsub(/ /, "", t)
        if (!(t in seen_t)) { seen_t[t] = 1; times[++nt] = t }
    }
    $4 !~ /^[0-9.]+$/ { next }
    !($6 in is_rd) && !($6 in is_wr) && !($6 in core) { next }
    {
        if (!($2 in seen_s)) { seen_s[$2] = 1; sockets[++ns] = $2 }
        key = t SUBSEP $2
        if ($6 in is_rd) { rd[key] += $4 * 64; has_bw[t] = 1 }
        else if ($6 in is_wr) { wr[key] += $4 * 64; has_bw[t] = 1 }
        else { val[core[$6], key] = $4 / $3; has[core[$6], t] = 1 }   # per core: $3 is the number of CPUs in the socket
    }
    END {
        print "rd,wr,time" > (out "/bw.csv")
        for (m in name) {
            hdr = ""
            for (s = 1; s <= ns; s++) hdr = hdr name[m] "." sockets[s] ","
            print hdr "time" > (out "/" m ".csv")
        }
        prev = 0
        for (i = 1; i <= nt; i++) {
            t = times[i]; dt = t - prev; prev = t
            # Skip intervals where perf did not count bandwidth, cycles or instructions
            if (!(t in has_bw) || !(("cycles", t) in has) || !(("instructions", t) in has)) continue
            if (!first) first = t
            last = t
            r = w = 0
            for (s = 1; s <= ns; s++) { r += rd[t, sockets[s]]; w += wr[t, sockets[s]] }
            printf "%.3f,%.3f,%s\n", r / ns / dt / 1e6, w / ns / dt / 1e6, t > (out "/bw.csv")
            for (m in name) {
                line = ""
                for (s = 1; s <= ns; s++) line = line sprintf("%.3f,", val[m, t SUBSEP sockets[s]])
                print line t > (out "/" m ".csv")
            }
        }
        print first "," last > (out "/timings.csv")
    }' "$1"
