/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef MEASUREMENT_ADAPTIVE_SWEEP_H
#define MEASUREMENT_ADAPTIVE_SWEEP_H

#include "BenchmarkConfig.h"
#include "CurveTracer.h"
#include "utils/ProgressTracker.h"
#include <functional>
#include <string>
#include <vector>

namespace measurement {
struct MeasuredPoint {
    ProbeStats stats;
    std::vector<BenchmarkResult> results;
};
using MeasurePoint = std::function<MeasuredPoint(size_t, int, double, bool, bool)>;
using AccountPoint = std::function<void(const std::vector<BenchmarkResult>&)>;
bool run_adaptive_sweep(const BenchmarkConfig& config, const std::vector<std::string>& labels,
                        ProgressTracker& progress, int& total_measurements,
                        const MeasurePoint& measure, const AccountPoint& account_progress,
                        int refinement_reserve = 0);
}

#endif
