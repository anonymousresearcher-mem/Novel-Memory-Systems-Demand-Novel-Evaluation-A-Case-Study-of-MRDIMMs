/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "power/PowerBackend.h"
#include "power/PowerLabelUtils.h"
#include "utils/FileUtils.h"
#include "utils/StringUtils.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <sys/stat.h>
#include <unistd.h>

static PowerMetricClass classify_powercap_name(const std::string& name) {
    if (string_utils::contains_ci(name, "dram") || string_utils::contains_ci(name, "memory"))
        return PowerMetricClass::MEMORY;
    if (string_utils::contains_ci(name, "psys") || string_utils::contains_ci(name, "system") || string_utils::contains_ci(name, "platform"))
        return PowerMetricClass::SYSTEM;
    if (string_utils::contains_ci(name, "package") || string_utils::contains_ci(name, "pkg"))
        return PowerMetricClass::CPU;
    if (string_utils::contains_ci(name, "core") || string_utils::contains_ci(name, "cpu"))
        return PowerMetricClass::CPU;
    return PowerMetricClass::CPU;
}

static bool is_intel_rapl_leaf(const std::string& dname) {
    if (dname.substr(0, 11) != "intel-rapl:") return false;
    int colons = 0;
    for (char c : dname) {
        if (c == ':') colons++;
    }
    return (colons == 1 || colons == 2);
}

static int parse_root_rapl_index(const std::string& dname) {
    if (dname.substr(0, 11) != "intel-rapl:") return -1;
    const char* p = dname.c_str() + 11;
    if (!std::isdigit(static_cast<unsigned char>(*p))) return -1;
    return static_cast<int>(std::strtol(p, nullptr, 10));
}

std::vector<PowerChannelInfo> PowercapBackend::discover(const std::vector<int>& sockets) {
    channels_.clear();
    std::error_code ec;
    if (!std::filesystem::is_directory("/sys/class/powercap", ec)) return channels_;

    std::map<int, int> root_to_socket;
    std::vector<PowerChannelInfo> raw_channels;

    if (!file_utils::for_each_dir_entry("/sys/class/powercap", [&](const std::string& dname) {
        if (!is_intel_rapl_leaf(dname)) return;

        std::string chan_path = "/sys/class/powercap/" + dname;
        if (!std::filesystem::is_directory(chan_path, ec)) return;

        PowerChannelInfo ch;
        ch.path = chan_path;
        ch.backend = PowerBackendType::POWERCAP;

        std::string name_str;
        if (file_utils::read_first_line(chan_path + "/name", name_str)) {
            ch.name = name_str;
        } else {
            ch.name = dname;
        }

        ch.socket_id = power_label::detect_socket_id(ch.name, {"socket", "package", "pkg", "skt", "cpu"});

        int root_idx = parse_root_rapl_index(dname);
        ch.max_range_uj = 0.0;
        double max_range = 0.0;
        if (file_utils::read_double_file(chan_path + "/max_energy_range_uj", max_range)) {
            ch.max_range_uj = max_range;
        }

        std::string energy_path = chan_path + "/energy_uj";
        struct stat est;
        ch.readable = (stat(energy_path.c_str(), &est) == 0 && access(energy_path.c_str(), R_OK) == 0);

        ch.metric_class = classify_powercap_name(ch.name);

        if (ch.metric_class == PowerMetricClass::CPU && ch.socket_id >= 0 && root_idx >= 0) {
            if (string_utils::contains_ci(ch.name, "package") || string_utils::contains_ci(ch.name, "pkg")) {
                root_to_socket[root_idx] = ch.socket_id;
            }
        }

        raw_channels.push_back(ch);
    })) {
        return channels_;
    }

    std::vector<std::pair<int, int>> pkg_entries(root_to_socket.begin(), root_to_socket.end());
    std::sort(pkg_entries.begin(), pkg_entries.end());

    for (auto& ch : raw_channels) {
        if (ch.socket_id < 0) {
            int root_idx = parse_root_rapl_index(ch.path.substr(ch.path.rfind('/') + 1));
            if (root_idx >= 0 && root_to_socket.count(root_idx)) {
                ch.socket_id = root_to_socket[root_idx];
            } else if (root_idx >= 0 && !pkg_entries.empty()) {
                for (auto it = pkg_entries.rbegin(); it != pkg_entries.rend(); ++it) {
                    if (it->first <= root_idx) {
                        ch.socket_id = it->second;
                        break;
                    }
                }
            }
        }

        if (ch.readable && power_socket_in(sockets, ch.socket_id)) {
            channels_.push_back(ch);
        }
    }

    return channels_;
}

bool PowercapBackend::read_energy_snapshot(std::map<std::string, double>& snapshot) {
    snapshot.clear();
    bool any = false;
    for (const auto& ch : channels_) {
        double val = 0.0;
        if (file_utils::read_double_file(ch.path + "/energy_uj", val)) {
            snapshot[ch.path] = val;
            any = true;
        }
    }
    return any;
}
