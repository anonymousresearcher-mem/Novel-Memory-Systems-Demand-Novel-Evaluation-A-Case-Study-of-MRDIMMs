/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */


#ifndef AMD_ZEN5_COUNTERS_H
#define AMD_ZEN5_COUNTERS_H

#include "x86/counters/AmdZen4Counters.h"

/**
 * @file AmdZen5Counters.h
 * @brief AMD Zen 5 counter strategy.
 */

/** @brief Counter discovery strategy for AMD Zen 5 systems. */
class AmdZen5Counters : public AmdZen4Counters {
public:
    /**
     * @brief Detects and returns the appropriate IMC counters for AMD Zen 5.
     *
     * Zen 5 exposes one memory-controller PMU per DDR5 channel (amd_umc_N) with
     * umc_cas_cmd.{all,rd,wr} events, which give per-channel DRAM CAS counts
     * directly. Falls back to the data-fabric (dram_channel_data_controller)
     * counters used by earlier Zen generations when amd_umc is unavailable.
     *
     * @see X86Counters::detectCasCounters() for detailed explanation.
     */
    CasCounterSelection detectCasCounters() override;
};

#endif
