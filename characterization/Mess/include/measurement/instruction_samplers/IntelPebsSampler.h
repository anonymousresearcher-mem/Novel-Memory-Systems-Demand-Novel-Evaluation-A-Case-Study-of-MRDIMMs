/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef INTEL_PEBS_SAMPLER_H
#define INTEL_PEBS_SAMPLER_H

#include "../InstructionSampler.h"
#include <string>
#include <thread>
#include <atomic>

/**
 * @file IntelPebsSampler.h
 * @brief Intel PEBS instruction-sampling backend.
 */

/**
 * @brief PMU event description used while probing PEBS load-latency support.
 */
struct PmuConfig {
    uint32_t    type;
    uint64_t    config;
    uint64_t    config1;          
    bool        use_weight_struct;
    const char *desc;
};

/**
 * @brief Collects load-to-use latency samples using Intel PEBS and `perf mem`.
 */
class IntelPebsSampler : public InstructionSampler {
public:
    IntelPebsSampler(uint64_t ldlat_threshold = 50, int sample_freq = 250, int verbosity = 0);
    ~IntelPebsSampler() override;

    bool is_available() const override;

    bool start_async(const std::vector<int>& cores, const std::vector<platform::ProcessId>& pids) override;

    InstructionSamplerStats stop_and_process(double cpu_freq_ghz) override;

    void cleanup() override;

private:
    uint64_t ldlat_threshold_;
    int sample_freq_;
    int verbosity_;

    std::vector<PmuConfig> discover_pmu_candidates() const;

    void sampling_thread_func();

    bool parse_perf_script_data(const std::string &perf_data_path,
                                const std::vector<platform::ProcessId> &pids,
                                std::vector<uint64_t> &ram_latencies);

    bool parse_perf_report_data(const std::string &perf_data_path,
                                const std::vector<platform::ProcessId> &pids,
                                std::vector<uint64_t> &ram_latencies);

    void collect_samples(const std::string &perf_data_path,
                         const std::vector<platform::ProcessId> &pids,
                         std::vector<uint64_t> &ram_latencies);

    std::atomic<bool> is_running_{false};
    std::atomic<bool> stop_requested_{false};
    std::thread sampling_thread_;
    std::string current_perf_data_path_;
    std::string current_perf_log_path_;
    pid_t perf_child_pid_ = -1;
    std::string selected_cpu_spec_;
};

#endif

