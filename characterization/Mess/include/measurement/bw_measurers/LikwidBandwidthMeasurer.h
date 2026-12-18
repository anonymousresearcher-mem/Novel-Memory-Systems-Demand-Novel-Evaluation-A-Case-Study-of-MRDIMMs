/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef LIKWID_BANDWIDTH_MEASURER_H
#define LIKWID_BANDWIDTH_MEASURER_H

#include "Measurement.h"
#include <string>
#include <vector>
#include <map>

/**
 * @file LikwidBandwidthMeasurer.h
 * @brief LIKWID-based implementation of the bandwidth measurer interface.
 */

/**
 * @brief Samples memory bandwidth through `likwid-perfctr`.
 */
class LikwidBandwidthMeasurer : public BandwidthMeasurer {
public:
    using BandwidthMeasurer::BandwidthMeasurer;

    bool sample_bandwidth(long long& cas_rd, long long& cas_wr, double& elapsed, const std::vector<int>& mem_nodes) const override;
    bool wait_for_stabilization(int& samples_taken, long long& last_cas_rd, long long& last_cas_wr, double& last_elapsed, int pause, int ratio, bool fast_resume, std::function<void()> on_sample) override;

    bool monitor_command(const std::string& command, 
                         MonitorCallback callback,
                         bool summary_mode) override;

    std::string find_likwid_binary() const;
    std::string build_event_string(const std::string& likwidCmd, const std::string& memType, CounterType type) const;

private:
    /** @brief Counter names resolved for one LIKWID memory channel. */
    struct MemoryChannel {
        std::string readCounter;
        std::string writeCounter;
    };

    /** @brief Counter names resolved for one LIKWID UPI channel. */
    struct UpiChannel {
        std::string readCounter;
        std::string writeCounter;
    };

    /** @brief Extra event mapping resolved from user-requested counters. */
    struct ResolvedExtraEvent {
        std::string eventName;
        std::string boxType;
        std::vector<std::string> resolvedStrings;
    };
    
    std::vector<MemoryChannel> parse_memory_counters(const std::string& output, const std::string& memType) const;
    std::vector<UpiChannel> parse_upi_counters(const std::string& output) const;
    std::vector<ResolvedExtraEvent> resolve_extra_counters(
        const std::string& likwidCmd,
        const std::string& bwEventString) const;
    
    void parse_likwid_header(const std::string& line, CounterType type,
                              std::vector<int>& rdIndices, std::vector<int>& wrIndices,
                              std::map<std::string, std::vector<int>>& extraIndices) const;
    std::pair<std::string, CounterType> determine_memory_type() const;

    mutable std::string cached_likwid_binary_;
    mutable std::map<CounterType, std::string> event_string_cache_;
    mutable std::vector<ResolvedExtraEvent> cached_resolved_extras_;
    mutable std::string cached_bw_event_string_;
    mutable bool extras_resolved_ = false;
};

#endif
