/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef SIFIVE_COUNTERS_H
#define SIFIVE_COUNTERS_H

#include "architecture/BandwidthCounterStrategy.h"

/**
 * @file SiFiveCounters.h
 * @brief SiFive-specific RISC-V counter strategy.
 */

/** @brief Counter discovery strategy for SiFive RISC-V systems. */
class SiFiveCounters : public BandwidthCounterStrategy {
public:
    /**
     * @brief Detects and returns the appropriate IMC counters.
     * @see RiscvCounters::detectCasCounters() for detailed explanation.
     */
    CasCounterSelection detectCasCounters() override;

    /**
     * @brief Retrieves the raw event codes for TLB miss counters.
     * @see RiscvCounters::getTlbMissCounters() for detailed explanation.
     */
    void getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) override;
};

#endif
