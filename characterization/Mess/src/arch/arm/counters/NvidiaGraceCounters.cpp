/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/arm/counters/NvidiaGraceCounters.h"
#include "utils/PmuSysfs.h"

CasCounterSelection NvidiaGraceCounters::detectCasCounters() {
    std::vector<std::string> read_events;
    std::vector<std::string> write_events;

    // Probe contiguous nvidia_scf_pmu_<i> instances. enumerate_indexed
    // preserves the historical "stop at the first gap after a hit" semantics.
    for (const auto& pmu : pmu_sysfs::enumerate_indexed("nvidia_scf_pmu", 16)) {
        read_events.push_back(pmu + "/cmem_rd_data/");
        write_events.push_back(pmu + "/cmem_wr_total_bytes/");
    }
    
    if (!read_events.empty() && !write_events.empty()) {
        CasCounterSelection selection;
        selection.perf_available = true;
        selection.read_events = read_events;
        selection.write_events = write_events;
        selection.has_read_write = true;
        return selection;
    }
    
    return discoverCasCountersForRequestedMeasurer();
}

void NvidiaGraceCounters::getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) {
    // Grace = Neoverse V2;
    // Neoverse/Cortex TLB events as Graviton3:
    //   https://developer.arm.com/documentation/PJDOC-466751330-593177/latest
    tlb1_raw = 0x34;  // DTLB_WALK:           "Access to data TLB causes a translation table walk"
    tlb2_raw = 0x4c;  // L1D_TLB_REFILL_RD:   "Attributable L1 data TLB refill, read"
    use_tlb1 = true;
    use_tlb2 = true;
}
