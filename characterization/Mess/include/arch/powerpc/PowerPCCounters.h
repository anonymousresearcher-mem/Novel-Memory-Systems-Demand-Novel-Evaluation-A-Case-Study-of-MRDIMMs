/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef POWERPC_COUNTERS_H
#define POWERPC_COUNTERS_H

#include "architecture/BandwidthCounterStrategy.h"

/**
 * @file PowerPCCounters.h
 * @brief PowerPC counter strategy.
 */

/** @brief Counter discovery strategy for PowerPC systems. */
class PowerPCCounters : public BandwidthCounterStrategy {
public:
    /**
     * @brief Detects and returns the appropriate CAS counters for PowerPC.
     * 
     * The term "CAS" is kept for historical consistency. On Power systems, this function 
     * identifies the specific memory controller or bus performance counters required 
     * to measure main memory bandwidth.
     * 
     * @return CasCounterSelection The selected counters and their configuration.
     */
    CasCounterSelection detectCasCounters() override;

    /**
     * @brief Retrieves the raw event codes for PowerPC TLB miss counters.
     * 
     * This function provides the hardware-specific event codes needed to monitor
     * TLB misses on PowerPC architectures, which are crucial for understanding memory access latency.
     * 
     * @param tlb1_raw Reference to store the first TLB miss counter event code.
     * @param tlb2_raw Reference to store the second TLB miss counter event code.
     * @param use_tlb1 Reference to a boolean indicating if the first counter should be used.
     * @param use_tlb2 Reference to a boolean indicating if the second counter should be used.
     */
    void getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) override;
};

#endif
