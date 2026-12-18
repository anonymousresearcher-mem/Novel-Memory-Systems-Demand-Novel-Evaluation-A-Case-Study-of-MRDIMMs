/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */
#ifndef TRAFFIC_GEN_ARRAY_CALIBRATOR_H
#define TRAFFIC_GEN_ARRAY_CALIBRATOR_H

#include <cstdint>
#include <functional>
#include <vector>

#include "KernelTypes.h"
#include "SystemDetection.h"

struct TrafficGenArrayProbeResult {
    uint64_t elements = 0;
    double bandwidth_gb_s = 0.0;
    double latency_ns = 0.0;
    bool ok = false;
};

struct TrafficGenArrayCalibrationResult {
    uint64_t selected_elements = 0;
    double best_bandwidth_gb_s = 0.0;
    std::vector<TrafficGenArrayProbeResult> probes;
};

class TrafficGenArrayCalibrator {
public:
    using ProbeFn = std::function<TrafficGenArrayProbeResult(uint64_t elements)>;

    explicit TrafficGenArrayCalibrator(int verbosity = 1);

    static uint64_t isa_capacity_multiplier(const KernelConfig& kernel_config);
    static std::vector<uint64_t> build_candidates(const KernelConfig& kernel_config,
                                                  const CPUCapabilities& capabilities);
    static uint64_t capacity_elements(const KernelConfig& kernel_config,
                                      const CPUCapabilities& capabilities);
    static uint64_t fallback_elements(const CPUCapabilities& capabilities);
    static uint64_t fallback_elements(const KernelConfig& kernel_config,
                                      const CPUCapabilities& capabilities);
    static std::vector<uint64_t> build_random_candidates(const CPUCapabilities& capabilities, uint64_t workers);
    static uint64_t random_capacity_elements(const CPUCapabilities& capabilities, uint64_t workers);

    TrafficGenArrayCalibrationResult run(const std::vector<uint64_t>& candidates,
                                         ProbeFn probe) const;
    TrafficGenArrayCalibrationResult run_until_settled(const std::vector<uint64_t>& candidates, ProbeFn probe) const;

private:
    int verbosity_;
};

#endif
