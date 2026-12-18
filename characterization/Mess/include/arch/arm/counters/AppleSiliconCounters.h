/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef APPLE_SILICON_COUNTERS_H
#define APPLE_SILICON_COUNTERS_H

#include "architecture/BandwidthCounterStrategy.h"

class AppleSiliconCounters : public BandwidthCounterStrategy {
public:
    AppleSiliconCounters() = default;

    CasCounterSelection detectCasCounters() override;
    void getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) override;

    double getPageWalkLatencyNs() const override { return -1.0; }
};

#endif
