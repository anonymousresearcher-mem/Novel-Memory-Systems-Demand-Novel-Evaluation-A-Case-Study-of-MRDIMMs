/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef GPU_BENCHMARK_EXECUTOR_H
#define GPU_BENCHMARK_EXECUTOR_H

#include "BenchmarkConfig.h"
#include "SystemDetection.h"
#include "Measurement.h"
#include "CurveTracer.h"
#include "utils/ProgressTracker.h"
#include "gpu/GpuWorker.h"
#include "measurement/AdaptiveSweep.h"
#include <map>
#include <vector>
#include <string>
#include <memory>

class GpuBenchmarkExecutor {
private:
    const BenchmarkConfig& config_;
    const CPUCapabilities& caps_;
    const GPUCapabilities& gpu_caps_;

    std::vector<BenchmarkResult> results_;
    std::vector<ExecutionMode> modes_;
    std::map<ExecutionMode, std::unique_ptr<MeasurementStorage>> storage_;
    std::unique_ptr<ProgressTracker> progress_tracker_;
    std::unique_ptr<GpuWorker> worker_;
    std::vector<std::string> metrics_;
    int flex_split_ = -1;

    bool build_worker(const std::vector<int>& ratios, const std::string& directory) const;
    std::string compute_architecture() const;
    bool measure_sample(ExecutionMode mode, int ratio_pct, int pause, BenchmarkResult& result);
    measurement::MeasuredPoint adaptive_probe(ExecutionMode mode, int ratio_pct, int pause, int& total_global_measurements, double bw_peak, bool count_progress = true, bool replace_existing = false);
    bool run_adaptive_for_ratio(int ratio_pct, int& total_global_measurements);

public:
    GpuBenchmarkExecutor(const BenchmarkConfig& config, const CPUCapabilities& caps, const GPUCapabilities& gpu_caps);
    ~GpuBenchmarkExecutor() = default;

    GpuBenchmarkExecutor(const GpuBenchmarkExecutor&) = delete;
    GpuBenchmarkExecutor& operator=(const GpuBenchmarkExecutor&) = delete;

    static bool check_environment();
    bool run();
    const std::vector<BenchmarkResult>& get_results() const { return results_; }
    double get_total_runtime() const { return progress_tracker_->total_runtime(); }
    const std::vector<double>& get_iteration_times() const { return progress_tracker_->iteration_times(); }
};

#endif
