/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef POWER_SOURCE_STRATEGY_H
#define POWER_SOURCE_STRATEGY_H

#include "power/PowerTypes.h"
#include "power/PowerBackend.h"
#include <memory>
#include <vector>
#include <iostream>

/**
 * @file PowerSourceStrategy.h
 * @brief Discovers and elects power backends for CPU, memory, and system metrics.
 */

/**
 * @brief Selects the preferred backend for each requested power metric class.
 */
class PowerSourceStrategy {
public:
    static PowerSourceStrategy& instance();

    void initialize(const std::vector<int>& sockets, bool detect_cpu = true, bool detect_mem = true, bool detect_sys = true);
    bool is_initialized() const { return initialized_; }
    const PowerElection& get_election() const { return election_; }
    void print_info(std::ostream& out, bool hbm_in_package = false) const;

private:
    PowerSourceStrategy() = default;
    PowerSourceStrategy(const PowerSourceStrategy&) = delete;
    PowerSourceStrategy& operator=(const PowerSourceStrategy&) = delete;

    void discover_all_backends();
    void elect_sources();

    bool initialized_ = false;
    std::vector<int> sockets_{0};
    PowerElection election_;
    bool detect_cpu_ = true;
    bool detect_mem_ = true;
    bool detect_sys_ = true;

    std::vector<PowerChannelInfo> all_channels_;
};

#endif
