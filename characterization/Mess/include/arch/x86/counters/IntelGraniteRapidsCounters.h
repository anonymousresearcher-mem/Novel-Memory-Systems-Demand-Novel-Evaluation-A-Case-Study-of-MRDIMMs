/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef INTEL_GRANITE_RAPIDS_COUNTERS_H
#define INTEL_GRANITE_RAPIDS_COUNTERS_H

#include "architecture/BandwidthCounterStrategy.h"

/**
 * @file IntelGraniteRapidsCounters.h
 * @brief Intel Granite Rapids counter strategy.
 */

/** @brief Counter discovery strategy for Intel Granite Rapids systems. */
class IntelGraniteRapidsCounters : public BandwidthCounterStrategy {
public:
    /**
     * @brief Detects and returns the appropriate IMC counters for Intel Granite Rapids.
     * @see X86Counters::detectCasCounters() for detailed explanation.
     */
    CasCounterSelection detectCasCounters() override;

    /**
     * @brief Retrieves the raw event codes for TLB miss counters on Intel Granite Rapids.
     * @see X86Counters::getTlbMissCounters() for detailed explanation.
     */
    void getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) override;
};

#endif
