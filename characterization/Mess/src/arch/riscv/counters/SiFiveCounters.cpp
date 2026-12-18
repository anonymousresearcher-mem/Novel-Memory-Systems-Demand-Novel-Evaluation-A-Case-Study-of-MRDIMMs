/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/riscv/counters/SiFiveCounters.h"

CasCounterSelection SiFiveCounters::detectCasCounters() {
    auto result = discoverCasCountersForRequestedMeasurer();
    
    if (!result.has_read_write && !result.has_combined_counter) {
        result.failure_reason = "SiFive RISC-V does not expose CAS counters via perf";
    }
    
    return result;
}

void SiFiveCounters::getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) {
    tlb1_raw = 0x0100;
    tlb2_raw = 0x0200;
    use_tlb1 = true;
    use_tlb2 = true;
}
