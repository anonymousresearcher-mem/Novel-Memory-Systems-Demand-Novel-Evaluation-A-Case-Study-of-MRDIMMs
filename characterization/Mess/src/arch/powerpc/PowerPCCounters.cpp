/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/powerpc/PowerPCCounters.h"

CasCounterSelection PowerPCCounters::detectCasCounters() {
    auto result = discoverCasCountersForRequestedMeasurer(
        {"PM_MBA0_READ_BYTES", "PM_MBA1_READ_BYTES", "PM_MBA2_READ_BYTES", "PM_MBA3_READ_BYTES",
         "PM_MBA4_READ_BYTES", "PM_MBA5_READ_BYTES", "PM_MBA6_READ_BYTES", "PM_MBA7_READ_BYTES"},
        {"PM_MBA0_WRITE_BYTES", "PM_MBA1_WRITE_BYTES", "PM_MBA2_WRITE_BYTES", "PM_MBA3_WRITE_BYTES",
         "PM_MBA4_WRITE_BYTES", "PM_MBA5_WRITE_BYTES", "PM_MBA6_WRITE_BYTES", "PM_MBA7_WRITE_BYTES"},
        {}
    );
    
    if (!result.has_read_write && !result.has_combined_counter) {
        result.failure_reason = "Power9 MBA (Memory Bus Analyzer) counters not found";
    }
    
    return result;
}

void PowerPCCounters::getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) {
    tlb1_raw = 0x300FC;
    tlb2_raw = 0x002D;
    use_tlb1 = true;
    use_tlb2 = true;
}
