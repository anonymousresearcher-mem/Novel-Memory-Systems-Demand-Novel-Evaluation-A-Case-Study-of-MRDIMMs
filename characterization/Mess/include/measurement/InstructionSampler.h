/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef INSTRUCTION_SAMPLER_H
#define INSTRUCTION_SAMPLER_H

#include <algorithm>
#include <numeric>
#include <vector>
#include <cstdint>
#include <sys/types.h>
#include "platform/Process.h"

/**
 * @file InstructionSampler.h
 * @brief Abstract interface for instruction-level latency sampling backends.
 */

/**
 * @brief Summary statistics returned by an instruction-sampling backend.
 */
struct InstructionSamplerStats {
    long long samples = 0;
    
    double mean_cycles = 0.0;
    double iqr_mean_cycles = 0.0;
    double min_cycles = 0.0;
    double median_cycles = 0.0;
    double p90_cycles = 0.0;
    double p95_cycles = 0.0;
    double p99_cycles = 0.0;
    double p99_9_cycles = 0.0;
    double max_cycles = 0.0;

    double mean_ns = 0.0;
    double iqr_mean_ns = 0.0;
    double min_ns = 0.0;
    double median_ns = 0.0;
    double p90_ns = 0.0;
    double p95_ns = 0.0;
    double p99_ns = 0.0;
    double p99_9_ns = 0.0;
    double max_ns = 0.0;

    std::vector<uint64_t> raw_latencies;
};

inline InstructionSamplerStats build_instruction_sampler_stats(std::vector<uint64_t> latencies,
                                                               double cpu_freq_ghz) {
    InstructionSamplerStats stats{};
    if (latencies.empty()) {
        return stats;
    }

    std::sort(latencies.begin(), latencies.end());
    stats.samples = static_cast<long long>(latencies.size());
    stats.raw_latencies = std::move(latencies);

    double sum = std::accumulate(stats.raw_latencies.begin(), stats.raw_latencies.end(), 0.0);
    stats.mean_cycles = sum / stats.samples;
    stats.min_cycles = stats.raw_latencies.front();
    stats.max_cycles = stats.raw_latencies.back();

    auto pct = [&](double p) -> double {
        size_t idx = static_cast<size_t>(p * (stats.raw_latencies.size() - 1));
        return stats.raw_latencies[idx];
    };

    stats.median_cycles = pct(0.50);
    stats.p90_cycles = pct(0.90);
    stats.p95_cycles = pct(0.95);
    stats.p99_cycles = pct(0.99);
    stats.p99_9_cycles = pct(0.999);

    size_t q1_idx = static_cast<size_t>(0.25 * (stats.raw_latencies.size() - 1));
    size_t q3_idx = static_cast<size_t>(0.75 * (stats.raw_latencies.size() - 1));
    double iqr_sum = std::accumulate(
        stats.raw_latencies.begin() + q1_idx,
        stats.raw_latencies.begin() + q3_idx + 1,
        0.0);
    stats.iqr_mean_cycles = iqr_sum / (q3_idx - q1_idx + 1);

    if (cpu_freq_ghz > 0.0) {
        stats.mean_ns = stats.mean_cycles / cpu_freq_ghz;
        stats.iqr_mean_ns = stats.iqr_mean_cycles / cpu_freq_ghz;
        stats.min_ns = stats.min_cycles / cpu_freq_ghz;
        stats.median_ns = stats.median_cycles / cpu_freq_ghz;
        stats.p90_ns = stats.p90_cycles / cpu_freq_ghz;
        stats.p95_ns = stats.p95_cycles / cpu_freq_ghz;
        stats.p99_ns = stats.p99_cycles / cpu_freq_ghz;
        stats.p99_9_ns = stats.p99_9_cycles / cpu_freq_ghz;
        stats.max_ns = stats.max_cycles / cpu_freq_ghz;
    }

    return stats;
}

/**
 * @brief Base class for hardware-backed instruction latency samplers.
 * 
 * Instead of relying on a software-based pointer chasing loop, modern architectures
 * support precise hardware instruction sampling (e.g., Intel PEBS, ARM SPE) which captures
 * the exact latency of individual memory instructions.
 * 
 */
class InstructionSampler {
public:
    virtual ~InstructionSampler() = default;

    virtual bool is_available() const = 0;

    virtual bool start_async(const std::vector<int>& cores, const std::vector<platform::ProcessId>& pids) = 0;

    virtual InstructionSamplerStats stop_and_process(double cpu_freq_ghz) = 0;

    virtual void cleanup() {}
};

#endif
