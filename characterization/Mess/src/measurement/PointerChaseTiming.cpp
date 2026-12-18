/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "measurement/PointerChaseTiming.h"
#include <cmath>

PointerChaseTiming resolve_pointer_chase_timing(double cycles, double thread_ns) {
    if (!std::isfinite(thread_ns) || thread_ns <= 0.0 ||
        !std::isfinite(cycles) || cycles < 0.0) return {};
    const double frequency_ghz = cycles / thread_ns;
    if (!std::isfinite(frequency_ghz)) return {};
    return {thread_ns, frequency_ghz};
}

double PointerChaseTiming::latencyNs(double accesses, double tlb_overhead_ns) const {
    if (!std::isfinite(accesses) || accesses <= 0.0 ||
        !std::isfinite(tlb_overhead_ns) || tlb_overhead_ns < 0.0 ||
        thread_ns <= tlb_overhead_ns) return 0.0;
    const double latency_ns = (thread_ns - tlb_overhead_ns) / accesses;
    return std::isfinite(latency_ns) ? latency_ns : 0.0;
}
