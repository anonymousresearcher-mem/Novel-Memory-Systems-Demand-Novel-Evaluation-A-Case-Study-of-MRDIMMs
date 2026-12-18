/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef WINDOWS_IMC_BANDWIDTH_MEASURER_H
#define WINDOWS_IMC_BANDWIDTH_MEASURER_H

#include "Measurement.h"

#include <memory>
#include <string>

/** @brief Intel bandwidth backend using the PCM msr driver. */
class WindowsImcBandwidthMeasurer : public BandwidthMeasurer {
public:
    WindowsImcBandwidthMeasurer(const BenchmarkConfig& config,
                                const system_info& sys_info,
                                const CPUCapabilities& caps,
                                MeasurementStorage* storage,
                                TrafficGenProcessManager* traffic_gen_manager,
                                std::function<std::vector<int>()> numa_resolver,
                                ExecutionMode mode = ExecutionMode::MULTISEQUENTIAL);
    ~WindowsImcBandwidthMeasurer() override;

    static bool counters_available(std::string& reason);
    bool init();
    const std::string& error() const { return error_; }

    bool sample_bandwidth(long long& cas_rd,
                          long long& cas_wr,
                          double& elapsed,
                          const std::vector<int>& mem_nodes) const override;

    bool wait_for_stabilization(int& samples_collected,
                                long long& bw_cas_rd,
                                long long& bw_cas_wr,
                                double& bw_elapsed,
                                int pause,
                                int ratio_pct,
                                bool reuse_existing_traffic_gen,
                                std::function<void()> on_sample_callback = nullptr) override;

    bool monitor_command(const std::string& command,
                         MonitorCallback callback,
                         bool summary_mode) override;

private:
    class Imc;
    std::unique_ptr<Imc> imc_;
    std::string error_;
};

#endif
