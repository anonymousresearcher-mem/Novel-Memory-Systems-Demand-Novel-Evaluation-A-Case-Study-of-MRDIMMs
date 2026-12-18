/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "power/PowerSourceStrategy.h"
#include "utils/StringUtils.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <string>

namespace {

bool is_hwmon_sysio_like(const std::string& label) {
    if (string_utils::contains_ci(label, "sysio")) return true;
    return string_utils::contains_word(label, "soc");
}

bool is_hwmon_cpu_like(const std::string& label) {
    return string_utils::contains_ci(label, "cpu") || string_utils::contains_ci(label, "vdd_cpu") || string_utils::contains_ci(label, "core");
}

bool is_hwmon_socket_total_like(const std::string& label) {
    if (is_hwmon_cpu_like(label) || is_hwmon_sysio_like(label)) return false;
    if (string_utils::contains_ci(label, "grace power")) return true;
    if (string_utils::contains_ci(label, "socket") && string_utils::contains_ci(label, "power")) return true;
    if (string_utils::contains_ci(label, "total") && string_utils::contains_ci(label, "power")) return true;
    if (string_utils::contains_ci(label, "platform") && string_utils::contains_ci(label, "power")) return true;
    if (string_utils::contains_ci(label, "system") && string_utils::contains_ci(label, "power")) return true;
    return false;
}

std::vector<PowerChannelInfo> prefer_hwmon_total_system_channels(const std::vector<PowerChannelInfo>& channels) {
    std::vector<PowerChannelInfo> totals;
    for (const auto& ch : channels) {
        if (is_hwmon_socket_total_like(ch.name)) {
            totals.push_back(ch);
        }
    }
    return totals.empty() ? channels : totals;
}

bool build_hwmon_derived_memory_channels(const std::vector<PowerChannelInfo>& all_channels,
                                         std::vector<PowerChannelInfo>& derived_channels) {
    derived_channels.clear();

    auto try_build = [&](bool want_energy) -> bool {
        const PowerChannelInfo* total_ch = nullptr;
        const PowerChannelInfo* cpu_ch = nullptr;
        const PowerChannelInfo* sysio_ch = nullptr;

        for (const auto& ch : all_channels) {
            if (ch.backend != PowerBackendType::HWMON || !ch.readable) continue;
            if (ch.is_energy_counter != want_energy) continue;

            if (ch.metric_class == PowerMetricClass::CPU) {
                if (!cpu_ch || is_hwmon_cpu_like(ch.name)) cpu_ch = &ch;
                continue;
            }

            if (ch.metric_class != PowerMetricClass::SYSTEM) continue;

            if (is_hwmon_sysio_like(ch.name)) {
                if (!sysio_ch) sysio_ch = &ch;
                continue;
            }

            if (is_hwmon_socket_total_like(ch.name)) {
                if (!total_ch) total_ch = &ch;
            }
        }

        if (!total_ch || !cpu_ch) return false;

        derived_channels.push_back(*total_ch);
        derived_channels.push_back(*cpu_ch);
        if (sysio_ch) derived_channels.push_back(*sysio_ch);
        return true;
    };

    if (try_build(true)) return true;
    return try_build(false);
}

const char* derived_mode_label(PowerDerivedMode mode) {
    switch (mode) {
        case PowerDerivedMode::HWMON_TOTAL_MINUS_CPU_SYSIO:
            return "derived total-CPU[-SoC]";
        case PowerDerivedMode::NONE:
            break;
    }
    return nullptr;
}


double probe_system_tdp_w() {
    return 0.0;
}

}

PowerSourceStrategy& PowerSourceStrategy::instance() {
    static PowerSourceStrategy inst;
    return inst;
}

void PowerSourceStrategy::initialize(const std::vector<int>& sockets, bool detect_cpu, bool detect_mem, bool detect_sys) {
    if (initialized_) return;
    sockets_.clear();
    for (int socket : sockets) {
        if (socket >= 0) sockets_.push_back(socket);
    }
    std::sort(sockets_.begin(), sockets_.end());
    sockets_.erase(std::unique(sockets_.begin(), sockets_.end()), sockets_.end());
    if (sockets_.empty()) sockets_.push_back(0);
    detect_cpu_ = detect_cpu;
    detect_mem_ = detect_mem;
    detect_sys_ = detect_sys;
    discover_all_backends();
    elect_sources();
    initialized_ = true;
}

void PowerSourceStrategy::discover_all_backends() {
    all_channels_.clear();

    PowercapBackend powercap;
    auto powercap_channels = powercap.discover(sockets_);
    all_channels_.insert(all_channels_.end(), powercap_channels.begin(), powercap_channels.end());

    HwmonBackend hwmon;
    auto hwmon_channels = hwmon.discover(sockets_);
    all_channels_.insert(all_channels_.end(), hwmon_channels.begin(), hwmon_channels.end());

    LmSensorsBackend lm_sensors;
    auto lm_sensors_channels = lm_sensors.discover(sockets_);
    all_channels_.insert(all_channels_.end(), lm_sensors_channels.begin(), lm_sensors_channels.end());

    IpmiBackend ipmi;
    auto ipmi_channels = ipmi.discover(sockets_);
    all_channels_.insert(all_channels_.end(), ipmi_channels.begin(), ipmi_channels.end());

    PerfPowerBackend perf;
    auto perf_channels = perf.discover(sockets_);
    all_channels_.insert(all_channels_.end(), perf_channels.begin(), perf_channels.end());
}

void PowerSourceStrategy::elect_sources() {
    election_ = PowerElection{};
    election_.sockets = sockets_;

    auto find_channels = [&](PowerMetricClass mc, PowerBackendType bt) -> std::vector<PowerChannelInfo> {
        std::vector<PowerChannelInfo> result;
        for (const auto& ch : all_channels_) {
            if (ch.metric_class == mc && ch.backend == bt && ch.readable) {
                result.push_back(ch);
            }
        }
        return result;
    };

    auto elect_metric = [&](PowerMetricClass mc,
                            const std::vector<PowerBackendType>& priority) -> PowerElection::MetricSource {
        PowerElection::MetricSource src;
        for (PowerBackendType bt : priority) {
            auto chs = find_channels(mc, bt);
            if (mc == PowerMetricClass::SYSTEM && bt == PowerBackendType::HWMON) {
                chs = prefer_hwmon_total_system_channels(chs);
            }
            if (!chs.empty()) {
                src.available = true;
                src.backend = bt;
                src.channels = std::move(chs);
                return src;
            }
        }
        return src;
    };

    if (detect_cpu_) {
        election_.cpu = elect_metric(PowerMetricClass::CPU,
            {PowerBackendType::POWERCAP, PowerBackendType::HWMON, PowerBackendType::IPMI, PowerBackendType::PERF});
    }

    if (detect_mem_) {
        election_.memory = elect_metric(PowerMetricClass::MEMORY,
            {PowerBackendType::POWERCAP, PowerBackendType::HWMON, PowerBackendType::LM_SENSORS,
             PowerBackendType::IPMI, PowerBackendType::PERF});

        if (!election_.memory.available) {
            std::vector<PowerChannelInfo> derived_channels;
            if (build_hwmon_derived_memory_channels(all_channels_, derived_channels)) {
                election_.memory.available = true;
                election_.memory.backend = PowerBackendType::HWMON;
                election_.memory.derived_mode = PowerDerivedMode::HWMON_TOTAL_MINUS_CPU_SYSIO;
                election_.memory.channels = std::move(derived_channels);
            }
        }
    }

    if (detect_sys_) {
        election_.system = elect_metric(PowerMetricClass::SYSTEM,
            {PowerBackendType::IPMI, PowerBackendType::POWERCAP, PowerBackendType::HWMON, PowerBackendType::PERF});
    }

    auto read_tdp_from_channels = [](const PowerElection::MetricSource& src) -> double {
        if (!src.available || src.backend != PowerBackendType::POWERCAP) return 0.0;
        double total_uw = 0.0;
        for (const auto& ch : src.channels) {
            double val = 0.0;
            std::ifstream f(ch.path + "/constraint_0_power_limit_uw");
            if (!(f >> val) || val <= 0.0) {
                val = 0.0;
                std::ifstream f2(ch.path + "/constraint_0_max_power_uw");
                f2 >> val;
            }
            if (val > 0.0) total_uw += val;
        }
        return total_uw / 1e6;
    };

    election_.cpu_tdp_w = read_tdp_from_channels(election_.cpu);
    election_.memory_tdp_w = read_tdp_from_channels(election_.memory);
    election_.system_tdp_w = probe_system_tdp_w();
}

void PowerSourceStrategy::print_info(std::ostream& out, bool hbm_in_package) const {
    out << "Power Source Discovery (socket" << (sockets_.size() > 1 ? "s " : " ");
    for (size_t i = 0; i < sockets_.size(); ++i) {
        out << (i > 0 ? "," : "") << sockets_[i];
    }
    out << "):" << std::endl;
    out << "  Total channels found: " << all_channels_.size() << std::endl;

    int n_powercap = 0, n_hwmon = 0, n_lm_sensors = 0, n_ipmi = 0, n_perf = 0;
    for (const auto& ch : all_channels_) {
        if (ch.backend == PowerBackendType::POWERCAP) n_powercap++;
        else if (ch.backend == PowerBackendType::HWMON) n_hwmon++;
        else if (ch.backend == PowerBackendType::LM_SENSORS) n_lm_sensors++;
        else if (ch.backend == PowerBackendType::IPMI) n_ipmi++;
        else if (ch.backend == PowerBackendType::PERF) n_perf++;
    }
    out << "    powercap: " << n_powercap << " channels" << std::endl;
    out << "    hwmon:    " << n_hwmon << " channels" << std::endl;
    out << "    sensors:  " << n_lm_sensors << " channels" << std::endl;
    out << "    ipmi:     " << n_ipmi << " channels" << std::endl;
    out << "    perf:     " << n_perf << " channels" << std::endl;

    out << "  Elected sources:" << std::endl;

    auto print_metric = [&](const char* label, const PowerElection::MetricSource& src) {
        out << "    " << label << ": ";
        if (src.available) {
            out << power_backend_to_string(src.backend)
                << " (" << src.channels.size() << " channel"
                << (src.channels.size() != 1 ? "s" : "") << ")";
            if (const char* mode = derived_mode_label(src.derived_mode)) {
                out << ", " << mode;
            }
            for (const auto& ch : src.channels) {
                out << std::endl << "      - " << ch.name << " [" << ch.path << "]";
                if (sockets_.size() > 1 && ch.socket_id >= 0) out << " socket " << ch.socket_id;
            }
        } else {
            out << "N/A";
        }
        out << std::endl;
    };

    print_metric("CPU power   ", election_.cpu);
    print_metric("Memory power", election_.memory);
    print_metric("System power", election_.system);

    if (hbm_in_package && detect_mem_) {
        out << (election_.memory.available
                    ? "  Note: memory power channels cover off-package DRAM, not the on-package HBM target; HBM energy is counted in CPU package power."
                    : "  Note: no separate HBM power domain is exposed; on-package HBM energy is counted in CPU package power.")
            << std::endl;
    }

    if (!election_.any_available()) {
        out << "  WARNING: No power reading strategy available. "
            << "Try running with sudo or report your system configuration to the authors." << std::endl;
    }

    if (election_.cpu_tdp_w > 0.0 || election_.memory_tdp_w > 0.0 || election_.system_tdp_w > 0.0) {
        out << "  TDP limits:" << std::endl;
        if (election_.cpu_tdp_w > 0.0)
            out << "    CPU:    " << std::fixed << std::setprecision(1) << election_.cpu_tdp_w << " W" << std::endl;
        if (election_.memory_tdp_w > 0.0)
            out << "    Memory: " << std::fixed << std::setprecision(1) << election_.memory_tdp_w << " W" << std::endl;
        if (election_.system_tdp_w > 0.0)
            out << "    System: " << std::fixed << std::setprecision(1) << election_.system_tdp_w << " W" << std::endl;
    }
}
