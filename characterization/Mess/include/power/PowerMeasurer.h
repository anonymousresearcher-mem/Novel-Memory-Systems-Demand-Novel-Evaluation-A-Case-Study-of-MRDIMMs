/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef POWER_MEASURER_H
#define POWER_MEASURER_H

#include "power/PowerTypes.h"
#include "power/PowerBackend.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

/**
 * @file PowerMeasurer.h
 * @brief Runtime coordinator for per-point power measurements.
 */

/**
 * @brief Starts and stops the elected power backends around one benchmark point.
 */
/**
 * @brief Coordinates the measurement of system and component-level power consumption.
 * 
 * Based on the chosen `PowerElection` strategy, this class manages the lifecycle of various
 * `PowerBackend` implementations (e.g., `powercap` / RAPL for Intel/AMD, `hwmon` for ARM server
 * SoCs, or out-of-band `IPMI`).
 * 
 * It wraps the start/stop sampling logic so the `BenchmarkExecutor` can safely capture the 
 * energy (in Joules) consumed strictly during the steady-state traffic generation phase.
 */
class PowerMeasurer {
public:
    PowerMeasurer(const PowerElection& election, int verbosity = 0);

    void set_target_pids(const std::vector<platform::ProcessId>& pids);
    bool start();
    PowerSample stop();
    bool is_running() const { return running_; }
    void take_ipmi_snapshot();

private:
    const PowerElection& election_;
    int verbosity_;
    bool running_ = false;

    std::map<std::string, double> energy_before_;
    std::map<std::string, double> hwmon_before_;
    std::chrono::steady_clock::time_point start_time_;
    std::map<std::string, PowerIntegral> lm_sensors_power_samples_;
    std::condition_variable lm_sensors_sampler_wakeup_;
    std::mutex lm_sensors_sampler_wait_mutex_;
    std::mutex lm_sensors_sampler_mutex_;
    std::thread lm_sensors_sampler_thread_;
    std::atomic<bool> lm_sensors_sampler_stop_{false};
    bool lm_sensors_sampling_enabled_ = false;

    std::map<std::string, PowerIntegral> hwmon_power_samples_;
    std::condition_variable hwmon_sampler_wakeup_;
    std::mutex hwmon_sampler_wait_mutex_;
    std::mutex hwmon_sampler_mutex_;
    std::thread hwmon_sampler_thread_;
    std::atomic<bool> hwmon_sampler_stop_{false};
    bool hwmon_sampling_enabled_ = false;

    std::unique_ptr<PowerBackend> cpu_backend_;
    std::unique_ptr<PowerBackend> memory_backend_;
    std::unique_ptr<PowerBackend> system_backend_;

    std::unique_ptr<PowerBackend> create_backend(PowerBackendType type);
    void record_lm_sensors_samples();
    void maybe_start_lm_sensors_sampler();
    void stop_lm_sensors_sampler();

    void record_hwmon_samples();
    void maybe_start_hwmon_sampler();
    void stop_hwmon_sampler();
};

#endif
