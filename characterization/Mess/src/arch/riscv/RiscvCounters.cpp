/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/riscv/RiscvCounters.h"

CasCounterSelection RiscvCounters::detectCasCounters() {
    auto result = discoverCasCountersForRequestedMeasurer();
    
    if (!result.has_read_write && !result.has_combined_counter) {
        result.failure_reason = "Generic RISC-V does not expose CAS counters via perf";
    }
    
    return result;
}

void RiscvCounters::getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) {
    tlb1_raw = 0;
    tlb2_raw = 0;
    use_tlb1 = false;
    use_tlb2 = false;
}
