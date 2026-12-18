/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef BANDWIDTH_SAMPLE_AGGREGATION_H
#define BANDWIDTH_SAMPLE_AGGREGATION_H

/**
 * @file BandwidthSampleAggregation.h
 * @brief Shared helpers for reducing bandwidth samples across measurer backends.
 */

namespace measurement {

/** @brief Aggregate CAS read/write counters over a stabilization sample window. */
struct CasCounterTotals {
    long long read = 0;
    long long write = 0;
};

template <typename Samples>
CasCounterTotals aggregate_cas_samples(const Samples& samples) {
    CasCounterTotals totals;
    for (const auto& sample : samples) {
        totals.read += sample.cas_rd;
        totals.write += sample.cas_wr;
    }
    return totals;
}

}

#endif
