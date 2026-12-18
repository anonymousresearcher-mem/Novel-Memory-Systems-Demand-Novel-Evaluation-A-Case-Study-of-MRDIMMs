/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/x86/counters/AmdZen4Counters.h"

CasCounterSelection AmdZen4Counters::detectCasCounters() {
    auto result = discoverCasCountersForRequestedMeasurer();
    
    if (!result.has_read_write && !result.has_combined_counter) {
        result.failure_reason = "AMD Zen4 dram_channel_data_controller counters not found";
    }
    
    return result;
}