/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/arm/counters/A64FXCounters.h"

CasCounterSelection A64FXCounters::detectCasCounters() {
    auto result = discoverCasCountersForRequestedMeasurer();

    const MeasurerType requested = get_requested_measurer_type();
    const bool use_perf_events = (requested == MeasurerType::AUTO || requested == MeasurerType::PERF);

    if (use_perf_events &&
        !result.has_read_write && !result.has_combined_counter) {
        // A64FX local-memory bandwidth is derived from core PMU events, not CAS counts.
        // Official references:
        //   - A64FX Microarchitecture Manual, p.85
        //      --> https://www.stonybrook.edu/commcms/ookami/support/_docs/A64FX_Microarchitecture_Manual_en_1.3.pdf
        //      --> Fujitsu A64FX documentation: https://github.com/fujitsu/A64FX/tree/master/doc
        //   - LIKWID arm64fx MEM group: groups/arm64fx/MEM.txt
        //      --> https://github.com/RRZE-HPC/likwid/blob/master/groups/arm64fx/MEM.txt
        
        // Formula:
        //   read  = (L2D_CACHE_REFILL - (L2D_SWAP_DM + L2D_CACHE_MIBMCH_PRF)) * 256 B
        //   write =  L2D_CACHE_WB * 256 B
        
        // perf raw event mapping:
        //   r17  = L2D_CACHE_REFILL
        //   r18  = L2D_CACHE_WB
        //   r325 = L2D_SWAP_DM
        //   r326 = L2D_CACHE_MIBMCH_PRF
        
        // AUTO resolves to perf on A64FX because these counters come from the
        // Linux core PMU rather than from socket-level CAS events.
        
        // The perf measurer applies the subtractive read formula only when
        // uses_read_subtract_formula is set, so all other systems keep the
        // standard read/write interpretation unchanged.
        result.read_events = {"r17"};
        result.write_events = {"r18"};
        result.read_subtract_events = {"r325", "r326"};
        result.has_read_write = true;
        result.uses_read_subtract_formula = true;
        result.perf_available = true;
        result.failure_reason = "";
    }
    
    return result;
}

void A64FXCounters::getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) {
    // A64FX PMU Events v1.2:
    //   https://github.com/fujitsu/A64FX/blob/master/doc/A64FX_PMU_Events_v1.2.pdf
    tlb1_raw = 0x002D;  // L2D_TLB_REFILL: "Attributable L2 data or unified TLB refill"
    tlb2_raw = 0x0005;  // L1D_TLB_REFILL: "Attributable L1 data or unified TLB refill"
    use_tlb1 = true;
    use_tlb2 = true;
}
