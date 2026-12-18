/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef INTEL_SPR_COUNTERS_H
#define INTEL_SPR_COUNTERS_H

#include "architecture/BandwidthCounterStrategy.h"

/**
 * @file IntelSPRCounters.h
 * @brief Intel Sapphire Rapids counter strategy.
 */

/** @brief Counter discovery strategy for Intel Sapphire Rapids systems. */
class IntelSPRCounters : public BandwidthCounterStrategy {
public:
    /**
     * @brief Detects and returns the appropriate IMC counters for Intel Sapphire Rapids.
     * @see X86Counters::detectCasCounters() for detailed explanation.
     */
    CasCounterSelection detectCasCounters() override;

    /**
     * @brief Retrieves the raw event codes for TLB miss counters on Intel Sapphire Rapids.
     * @see X86Counters::getTlbMissCounters() for detailed explanation.
     */
    void getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) override;
};

#endif
