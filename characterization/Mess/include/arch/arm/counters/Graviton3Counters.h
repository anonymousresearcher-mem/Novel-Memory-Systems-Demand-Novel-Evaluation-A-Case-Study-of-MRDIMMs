/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef GRAVITON3_COUNTERS_H
#define GRAVITON3_COUNTERS_H

#include "arm/ArmCounters.h"

/**
 * @file Graviton3Counters.h
 * @brief AWS Graviton3 counter strategy.
 */

/** @brief Counter discovery strategy for AWS Graviton3 systems. */
class Graviton3Counters : public ArmCounters {
public:
    /**
     * @brief Detects and returns the appropriate IMC counters.
     * @see ArmCounters::detectCasCounters() for detailed explanation.
     */
    CasCounterSelection detectCasCounters() override;

    /**
     * @brief Retrieves the raw event codes for TLB miss counters.
     * @see ArmCounters::getTlbMissCounters() for detailed explanation.
     */
    void getTlbMissCounters(uint64_t& tlb1_raw, uint64_t& tlb2_raw, bool& use_tlb1, bool& use_tlb2) override;
};

#endif
