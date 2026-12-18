/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */


#include "arch/x86/counters/AmdZen5Counters.h"

CasCounterSelection AmdZen5Counters::detectCasCounters() {
    std::string umc_failure;
    if (get_requested_measurer_type() != MeasurerType::VTUNE) {
        CasCounterSelection umc = discoverAmdUmcFromPerf();
        if (umc.has_read_write) {
            return umc;
        }
        umc_failure = umc.failure_reason;
    }

    auto result = discoverCasCountersForRequestedMeasurer();

    if (!result.has_read_write && !result.has_combined_counter) {
        result.failure_reason = "AMD Zen5 amd_umc counters not found";
        if (!umc_failure.empty()) {
            result.failure_reason += " (" + umc_failure + ")";
        }
        result.failure_reason += " and no dram_channel_data_controller counters available";
    }

    return result;
}
