/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/x86/counters/AmdZenCounters.h"

CasCounterSelection AmdZenCounters::detectCasCounters() {
    auto result = discoverCasCountersForRequestedMeasurer();
    
    if (!result.has_read_write && !result.has_combined_counter) {
        result.failure_reason = "AMD Zen dram_channel_data_controller counters not found";
    }
    
    return result;
}

void AmdZenCounters::getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) {
    // AMD Zen memory PMU events (kernel JSON, same encoding for Zen3/Zen4):
    //   https://github.com/torvalds/linux/blob/master/tools/perf/pmu-events/arch/x86/amdzen4/memory.json
    tlb1_raw = 0xF045;  // ls_l1_d_tlb_miss.all_l2_miss: "L1 DTLB misses that miss the L2 DTLB (page walks)"
    tlb2_raw = 0x0F45;  // ls_l1_d_tlb_miss.*_l2_h:     "L1 DTLB misses that hit the L2 DTLB (STLB hits)"
    use_tlb1 = true;
    use_tlb2 = true;
}
