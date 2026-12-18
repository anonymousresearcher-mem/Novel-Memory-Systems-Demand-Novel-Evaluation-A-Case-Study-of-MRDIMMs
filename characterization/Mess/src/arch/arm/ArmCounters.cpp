/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/arm/ArmCounters.h"

ArmCounters::ArmCounters(const CPUCapabilities& caps) {
    (void)caps;
}

CasCounterSelection ArmCounters::detectCasCounters() {
    return discoverCasCountersForRequestedMeasurer();
}

void ArmCounters::getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) {
    // ARMv8 architectural events; slot ordering matches ArmCounters::computeTlbOverheadNs
    // (slot1 = page-walk count, slot2 = L1D TLB refill count). STLB hits are then
    // derived as (slot2 - slot1) by the latency formula.
    tlb1_raw = 0x002D; // L2D_TLB_REFILL: page-walks triggered (a.k.a. L2 TLB misses)
    tlb2_raw = 0x0005; // L1D_TLB_REFILL: L1 data TLB refills (L1 misses)
    use_tlb1 = true;
    use_tlb2 = true;
}
