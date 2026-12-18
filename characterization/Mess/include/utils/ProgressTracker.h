/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef UTILS_PROGRESS_TRACKER_H
#define UTILS_PROGRESS_TRACKER_H

#include <chrono>
#include <map>
#include <string>
#include <vector>

/**
 * @file ProgressTracker.h
 * @brief Tracks benchmark progress, timing, and min/max summaries.
 */

/**
 * @brief Maintains progress and timing state for a benchmark sweep.
 */
class ProgressTracker {
public:
    explicit ProgressTracker(int total_steps);

    void start_benchmark(int total_iterations);
    void start_iteration();
    double finish_iteration();

    void increment_completed_iterations();
    void reset_completed_iterations(int count) { completed_iterations_ = count; }
    int completed_iterations() const { return completed_iterations_; }

    void set_adaptive_info(int total_mode_runs,
                           int point_reps,
                           int max_points_per_run = 0,
                           int modes_per_ratio = 0);
    int record_adaptive_run(int discovered_points);
    int estimate_with_active_runs(int active_runs, int points_in_progress, int segments_above);

    void set_current_ratio(int current_ratio, int total_ratios);

    std::string format_progress(int completed,int total_measurements,int remaining_iterations) const;
    
    void record_iteration_time(double seconds);

    double total_runtime() const { return cumulative_iteration_time_; }
    const std::vector<double>& iteration_times() const { return iteration_times_; }


private:
    double elapsed_seconds() const;

    std::chrono::steady_clock::time_point benchmark_start_time_;
    std::chrono::steady_clock::time_point iteration_start_time_;
    double cumulative_iteration_time_;
    int completed_iterations_;
    int total_global_iterations_;
    bool show_eta_;
    double ema_iteration_time_;
    double trimmed_mean_iteration_time_;
    std::vector<double> iteration_times_;
    mutable float max_displayed_progress_;

    int current_ratio_index_ = 0;
    int total_ratios_ = 0;

    int adaptive_total_mode_runs_ = 0;
    int adaptive_completed_runs_ = 0;
    int adaptive_total_discovered_ = 0;
    double ema_discovered_points_ = 0.0;
    int adaptive_point_reps_ = 1;
    int adaptive_max_points_per_run_ = 0;
    int adaptive_modes_per_ratio_ = 0;
    int adaptive_current_run_points_ = 0;
    int adaptive_current_run_est_total_ = 0;
};

#endif
