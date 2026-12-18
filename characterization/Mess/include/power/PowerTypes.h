/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef POWER_TYPES_H
#define POWER_TYPES_H

#include <string>
#include <vector>
#include <map>
#include <algorithm>

/**
 * @file PowerTypes.h
 * @brief Shared enums and data structures for power-source discovery and sampling.
 */

enum class PowerMetricClass { CPU, MEMORY, SYSTEM };
enum class PowerBackendType { POWERCAP, HWMON, LM_SENSORS, IPMI, PERF, NONE };
enum class PowerDerivedMode { NONE, HWMON_TOTAL_MINUS_CPU_SYSIO };

/**
 * @brief Metadata for one discoverable power or energy channel.
 */
struct PowerChannelInfo {
    std::string path;
    std::string path_aux;
    std::string name;
    PowerMetricClass metric_class;
    PowerBackendType backend;
    int socket_id = -1;
    bool readable = false;
    bool is_energy_counter = false;
    double max_range_uj = 0.0;
};

/**
 * @brief Result of electing a power source for each metric class.
 */
struct PowerElection {
    /** @brief Selected source for one metric class. */
    struct MetricSource {
        bool available = false;
        PowerBackendType backend = PowerBackendType::NONE;
        PowerDerivedMode derived_mode = PowerDerivedMode::NONE;
        std::vector<PowerChannelInfo> channels;
    };
    MetricSource cpu;
    MetricSource memory;
    MetricSource system;
    std::vector<int> sockets;
    double cpu_tdp_w = 0.0;
    double memory_tdp_w = 0.0;
    double system_tdp_w = 0.0;

    bool any_available() const {
        return cpu.available || memory.available || system.available;
    }
};

inline bool power_socket_in(const std::vector<int>& sockets, int socket) {
    return std::find(sockets.begin(), sockets.end(), socket) != sockets.end();
}

struct PowerIntegral {
    double joules = 0.0;
    double last_watts = 0.0;
    double last_seconds = 0.0;
    bool sampled = false;

    void add(double watts, double seconds) {
        const double dt = std::max(0.0, seconds - last_seconds);
        joules += (sampled ? 0.5 * (last_watts + watts) : watts) * dt;
        last_watts = watts;
        last_seconds = seconds;
        sampled = true;
    }

    double average(double duration) const {
        if (!sampled || duration <= 0.0) return 0.0;
        return (joules + last_watts * std::max(0.0, duration - last_seconds)) / duration;
    }
};

/**
 * @brief Aggregated power and energy values for one benchmark point.
 */
struct PowerSample {
    double cpu_w = 0.0;
    double memory_w = 0.0;
    double system_w = 0.0;
    double cpu_j = 0.0;
    double memory_j = 0.0;
    double system_j = 0.0;
    double duration_s = 0.0;
    bool has_cpu = false;
    bool has_memory = false;
    bool has_system = false;
};

inline std::string power_backend_to_string(PowerBackendType t) {
    switch (t) {
        case PowerBackendType::POWERCAP: return "powercap";
        case PowerBackendType::HWMON:    return "hwmon";
        case PowerBackendType::LM_SENSORS: return "lm-sensors";
        case PowerBackendType::IPMI:     return "ipmi";
        case PowerBackendType::PERF:     return "perf";
        case PowerBackendType::NONE:     return "none";
    }
    return "unknown";
}

#endif
