/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/x86/X86Counters.h"

CasCounterSelection X86Counters::detectCasCounters() {
    return discoverCasCountersForRequestedMeasurer();
}

void X86Counters::getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) {
    // Intel fallback (SPR-family encoding); see per-uarch counter classes for refs.
    tlb1_raw = 0x1012;  // DTLB_LOAD_MISSES.WALK_PENDING
    tlb2_raw = 0x2012;  // DTLB_LOAD_MISSES.STLB_HIT
    use_tlb1 = true;
    use_tlb2 = true;
}
