/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef AMD_UPROF_BANDWIDTH_MEASURER_H
#define AMD_UPROF_BANDWIDTH_MEASURER_H

#include "Measurement.h"

#include <string>
#include <vector>

/** @brief AMD bandwidth backend using AMDuProfPcm. */
class AMDuProfBandwidthMeasurer : public BandwidthMeasurer {
public:
    using BandwidthMeasurer::BandwidthMeasurer;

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

    std::string find_uprof_binary() const;
    static bool counters_available(std::string& reason);
};

#endif
