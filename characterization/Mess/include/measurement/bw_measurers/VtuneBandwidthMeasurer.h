/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef VTUNE_BANDWIDTH_MEASURER_H
#define VTUNE_BANDWIDTH_MEASURER_H

#include "Measurement.h"
#include "measurement/VtuneCollection.h"

/**
 * @file VtuneBandwidthMeasurer.h
 * @brief VTune-based implementation of the bandwidth measurer interface.
 */

/**
 * @brief Samples memory bandwidth through Intel VTune.
 */
class VtuneBandwidthMeasurer : public BandwidthMeasurer {
public:
    using BandwidthMeasurer::BandwidthMeasurer;

    bool sample_bandwidth(long long& cas_rd, long long& cas_wr, double& elapsed, const std::vector<int>& mem_nodes) const override;

    bool wait_for_stabilization(int& samples_collected, long long& bw_cas_rd, long long& bw_cas_wr, double& bw_elapsed, int pause, int ratio_pct, bool reuse_existing_traffic_gen, std::function<void()> on_sample_callback = nullptr) override;

    bool monitor_command(const std::string& command,
                         MonitorCallback callback,
                         bool summary_mode) override;

    std::string find_vtune_binary() const;

    /**
     * @brief Absolute path of the vtune binary, or empty when it is not installed.
     *
     * Static so AUTO resolution can ask before a measurer exists. No spawn.
     */
    static std::string locate_binary();

    static bool process_elevated();

    /**
     * @brief Whether VTune can actually read this machine's memory controllers.
     *
     * Installed is not working: a hypervisor or missing driver leaves a
     * collection that exits cleanly and reports nothing. Runs one real
     * collection per counter set tried, cached with the measurer's own probe.
     */
    static bool probe_available(int verbosity);

    /**
     * @brief Why VTune cannot collect here, phrased as something to do about it.
     *
     * Empty when VTune is absent or working. An unregistered driver and an
     * unsupported processor otherwise fail identically.
     */
    static std::string setup_guidance();
private:
    std::unique_ptr<measurement::vtune::CollectionSession> collection_ = measurement::vtune::make_collection_session();
};

#endif
