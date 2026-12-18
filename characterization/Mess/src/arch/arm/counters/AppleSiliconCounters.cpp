/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/arm/counters/AppleSiliconCounters.h"

CasCounterSelection AppleSiliconCounters::detectCasCounters() {
    CasCounterSelection selection;
    selection.perf_available = true;
    selection.has_read_write = true;
    selection.read_events = {"AMC.DCS_RD"};
    selection.write_events = {"AMC.DCS_WR"};
    selection.bytes_per_cas = 1;
    return selection;
}

void AppleSiliconCounters::getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw,
                                              bool& use_tlb1, bool& use_tlb2) {
    tlb1_raw = 0;
    tlb2_raw = 0;
    use_tlb1 = false;
    use_tlb2 = false;
}
