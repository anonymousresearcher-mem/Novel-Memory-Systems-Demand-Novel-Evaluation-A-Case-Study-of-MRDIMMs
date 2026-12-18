/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef AMD_ZEN4_COUNTERS_H
#define AMD_ZEN4_COUNTERS_H

#include "x86/counters/AmdZenCounters.h"

/**
 * @file AmdZen4Counters.h
 * @brief AMD Zen 4 counter strategy.
 */

/** @brief Counter discovery strategy for AMD Zen 4 systems. */
class AmdZen4Counters : public AmdZenCounters {
public:
    /**
     * @brief Detects and returns the appropriate IMC counters for AMD Zen 4.
     * @see X86Counters::detectCasCounters() for detailed explanation.
     */
    CasCounterSelection detectCasCounters() override;
};

#endif
