/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef ARM_SPE_SAMPLER_H
#define ARM_SPE_SAMPLER_H

#include "../InstructionSampler.h"
#include <string>
#include <thread>
#include <atomic>
#include <vector>
#include <cstdint>

/**
 * @file ArmSpeSampler.h
 * @brief ARM SPE instruction-sampling backend.
 */

/**
 * @brief Collects load-to-use latency samples using ARM SPE through `perf`.
 */
class ArmSpeSampler : public InstructionSampler {
public:
    ArmSpeSampler(uint64_t min_latency_threshold = 50, int sample_period = 4096, int verbosity = 0);
    ~ArmSpeSampler() override;

    static std::string availability_diagnostic();
    bool is_available() const override;
    bool start_async(const std::vector<int>& cores, const std::vector<platform::ProcessId>& pids) override;
    InstructionSamplerStats stop_and_process(double cpu_freq_ghz) override;
    void cleanup() override;

private:
    uint64_t min_latency_threshold_;
    int sample_period_;
    int verbosity_;

    std::atomic<bool> is_running_{false};
    std::atomic<bool> stop_requested_{false};
    std::thread sampling_thread_;
    std::string current_perf_data_path_;
    std::string current_perf_log_path_;
    pid_t perf_child_pid_ = -1;
    std::string selected_cpu_spec_;
    std::string selected_pid_spec_;

    void sampling_thread_func();

    bool parse_perf_script_output(const std::string& perf_data_path,
                                  std::vector<uint64_t>& latencies);

    static bool probe_spe_record(const std::string& pmu_name);
    static bool detect_spe_pmu();
    static std::string spe_pmu_name();
};

#endif

