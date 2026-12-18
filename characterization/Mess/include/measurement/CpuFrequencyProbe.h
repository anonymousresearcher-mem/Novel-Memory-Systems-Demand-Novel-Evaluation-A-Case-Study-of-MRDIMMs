/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef CPU_FREQUENCY_PROBE_H
#define CPU_FREQUENCY_PROBE_H

#include <cstdint>
#include <string>
#include <vector>

struct CpuFrequencySample {
    uint64_t cycles = 0;
    uint64_t time_enabled_ns = 0;
    uint64_t time_running_ns = 0;
    double thread_seconds = 0.0;
    int cpu = -1;
};

struct CpuFrequencyProbeResult {
    double frequency_ghz = 0.0;
    double spread_pct = 0.0;
    int cpu = -1;
    std::string error;
    bool ok() const { return frequency_ghz > 0.0 && error.empty(); }
};

// Validates counter coverage and CPU identity, then takes a stable median.
CpuFrequencyProbeResult summarize_cpu_frequency_samples(
    int cpu, const std::vector<CpuFrequencySample>& samples);

// Runs on the pointer-chase CPU and restores the calling thread's affinity.
CpuFrequencyProbeResult probe_cpu_frequency(int cpu);

#endif
