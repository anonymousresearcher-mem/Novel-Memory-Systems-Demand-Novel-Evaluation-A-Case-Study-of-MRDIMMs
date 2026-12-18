/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef RESULTS_PROCESSOR_H
#define RESULTS_PROCESSOR_H

#include "BenchmarkConfig.h"
#include "BenchmarkExecutor.h"
#include <vector>
#include <string>
#include <memory>
#include <ostream>

/**
 * @file ResultsProcessor.h
 * @brief Post-processing helpers for benchmark results and profile output.
 */

/**
 * @brief Formats benchmark results for console, JSON, CSV, and profile-oriented outputs.
 */
/**
 * @brief Processes, aggregates, and formats benchmark measurements for output.
 * 
 * After the `BenchmarkExecutor` finishes all traffic iterations, this class takes 
 * the raw `BenchmarkResult` structs and formats them into the final output representations.
 * It handles the calculation of derived metrics (like Read/Write split percentages), 
 * terminal-friendly table printing, CSV output generation, and JSON exporting.
 * It also prints timing statistics indicating the total wall-clock duration of the runs.
 */
class ResultsProcessor {
private:
    const BenchmarkConfig& config_;
    std::vector<BenchmarkResult> results_;
    double total_runtime_;
    std::vector<double> iteration_times_;

    void print_timing_statistics() const;

public:
    /** @brief Creates a processor bound to the active benchmark configuration. */
    ResultsProcessor(const BenchmarkConfig& config);
    ~ResultsProcessor() = default;

    /**
     * @brief Processes a completed benchmark run.
     * @param results Benchmark points to process.
     * @param total_runtime Aggregate runtime in seconds.
     * @param iteration_times Per-iteration runtime values in seconds.
     * @return `true` on success.
     */
    bool process(const std::vector<BenchmarkResult>& results, double total_runtime = 0.0, const std::vector<double>& iteration_times = {});
};

#endif
