/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/x86/counters/IntelSkylakeCounters.h"

CasCounterSelection IntelSkylakeCounters::detectCasCounters() {
    return discoverCasCountersForRequestedMeasurer();
}

void IntelSkylakeCounters::getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) {
    // Intel Skylake-X memory PMU events (kernel JSON):
    //   https://github.com/torvalds/linux/blob/master/tools/perf/pmu-events/arch/x86/skylakex/memory.json
    tlb1_raw = 0x1008;  // DTLB_LOAD_MISSES.WALK_PENDING: "Cycles when at least one PMH is busy with a page walk for a load"
    tlb2_raw = 0x2008;  // DTLB_LOAD_MISSES.STLB_HIT:    "Loads that miss the DTLB and hit the STLB"
    use_tlb1 = true;
    use_tlb2 = true;
}
