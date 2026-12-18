/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef IOREPORT_BANDWIDTH_MEASURER_H
#define IOREPORT_BANDWIDTH_MEASURER_H

#include "Measurement.h"

class IOReportBandwidthMeasurer : public BandwidthMeasurer {
public:
    IOReportBandwidthMeasurer(const BenchmarkConfig& config,
                              const system_info& sys_info,
                              const CPUCapabilities& caps,
                              MeasurementStorage* storage,
                              TrafficGenProcessManager* traffic_gen_manager,
                              std::function<std::vector<int>()> numa_resolver,
                              ExecutionMode mode = ExecutionMode::MULTISEQUENTIAL);
    ~IOReportBandwidthMeasurer() override;

    bool sample_bandwidth(long long& cas_rd, long long& cas_wr, double& elapsed,
                          const std::vector<int>& mem_nodes) const override;
    bool pools_stabilized_window() const override { return true; }

    bool wait_for_stabilization(int& samples_collected, long long& bw_cas_rd, long long& bw_cas_wr,
                                double& bw_elapsed, int pause, int ratio_pct,
                                bool reuse_existing_traffic_gen,
                                std::function<void()> on_sample_callback = nullptr) override;

private:
    struct IOReportState;
    IOReportState* state_ = nullptr;

    bool ensure_subscribed() const;
    void reset_subscription() const;
    bool restart_dcs_window() const;
    bool read_dcs_delta(long long& rd_bytes, long long& wr_bytes, double& dt_seconds) const;
};

#endif
