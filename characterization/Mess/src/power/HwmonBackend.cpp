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
#include "utils/CpuTopology.h"
#include "utils/FileUtils.h"
#include "utils/StringUtils.h"

#include <cctype>
#include <dirent.h>
#include <filesystem>
#include <set>
#include <unistd.h>

namespace {

int get_device_socket(const std::string& base_dir) {
    std::string val;
    if (!file_utils::read_first_line(base_dir + "/numa_node", val)) return -1;
    int node = -1;
    try {
        node = std::stoi(val);
    } catch (...) {
        return -1;
    }
    return node >= 0 ? cpu_topology::socket_index_of_memory_node(node) : -1;
}

PowerMetricClass classify_hwmon_label(const std::string& label) {
    if (string_utils::contains_ci(label, "dram") || string_utils::contains_ci(label, "memory") ||
        string_utils::contains_ci(label, "vddq") || string_utils::contains_ci(label, "vdd2"))
        return PowerMetricClass::MEMORY;
    if (string_utils::contains_ci(label, "cpu") || string_utils::contains_ci(label, "core") || string_utils::contains_ci(label, "vdd_cpu"))
        return PowerMetricClass::CPU;
        
    if (string_utils::contains_ci(label, "sysio") || string_utils::contains_word(label, "soc"))
        return PowerMetricClass::SYSTEM;
        
    if (string_utils::contains_ci(label, "socket") || string_utils::contains_ci(label, "total") ||
        string_utils::contains_ci(label, "platform") || string_utils::contains_ci(label, "grace power"))
        return PowerMetricClass::SYSTEM;
    if (string_utils::contains_ci(label, "system"))
        return PowerMetricClass::SYSTEM;
    return PowerMetricClass::SYSTEM;
}

bool parse_sensor_file(const std::string& name, std::string& idx_out, bool& is_energy) {
    is_energy = false;
    if (name.substr(0, 5) == "power") {
        size_t i = 5;
        idx_out.clear();
        while (i < name.size() && std::isdigit(static_cast<unsigned char>(name[i]))) {
            idx_out += name[i];
            i++;
        }
        if (idx_out.empty()) return false;
        std::string suffix = name.substr(i);
        return suffix == "_average" || suffix == "_input";
    } else if (name.substr(0, 6) == "energy") {
        size_t i = 6;
        idx_out.clear();
        while (i < name.size() && std::isdigit(static_cast<unsigned char>(name[i]))) {
            idx_out += name[i];
            i++;
        }
        if (idx_out.empty()) return false;
        std::string suffix = name.substr(i);
        if (suffix == "_input") {
            is_energy = true;
            return true;
        }
    }
    return false;
}

}

std::vector<PowerChannelInfo> HwmonBackend::discover(const std::vector<int>& sockets) {
    channels_.clear();
    if (sockets.empty()) return channels_;

    DIR* root = opendir("/sys/class/hwmon");
    if (!root) return channels_;

    std::error_code ec;

    struct dirent* hent;
    while ((hent = readdir(root)) != nullptr) {
        std::string dname = hent->d_name;
        if (dname == "." || dname == "..") continue;

        std::string hwmon_dir = "/sys/class/hwmon/" + dname;
        if (!std::filesystem::is_directory(hwmon_dir, ec)) continue;

        std::string hwmon_name = "hwmon";
        file_utils::read_first_line(hwmon_dir + "/name", hwmon_name);

        std::string base_dir = hwmon_dir;
        DIR* base = opendir(base_dir.c_str());
        if (!base) continue;
        bool has_sensor_files = false;
        struct dirent* probe;
        while ((probe = readdir(base)) != nullptr) {
            std::string nm = probe->d_name;
            if (std::filesystem::is_directory(hwmon_dir + "/" + nm, ec)) continue;
            if (nm.compare(0, 5, "power") == 0 || nm.compare(0, 6, "energy") == 0 ||
                nm.compare(0, 4, "curr") == 0 ||
                (nm.compare(0, 2, "in") == 0 && nm.find("_input") != std::string::npos)) {
                has_sensor_files = true;
                break;
            }
        }
        if (!has_sensor_files) {
            closedir(base);
            std::string device_dir = hwmon_dir + "/device";
            if (!std::filesystem::is_directory(device_dir, ec)) continue;
            base_dir = device_dir;
            base = opendir(base_dir.c_str());
            if (!base) continue;
        } else {
            rewinddir(base);
        }

        std::set<std::string> seen_power_indices;

        struct dirent* sent;
        while ((sent = readdir(base)) != nullptr) {
            std::string idx;
            bool is_energy = false;
            if (!parse_sensor_file(sent->d_name, idx, is_energy)) continue;

            std::string avg_path = base_dir + "/" + sent->d_name;
            if (access(avg_path.c_str(), R_OK) != 0) continue;

            std::string label;
            std::string prefix = is_energy ? "energy" : "power";
            std::string label_path = base_dir + "/" + prefix + idx + "_label";
            std::string oem_path = base_dir + "/" + prefix + idx + "_oem_info";
            if (!file_utils::read_first_line(label_path, label)) {
                file_utils::read_first_line(oem_path, label);
            }
            if (label.empty()) {
                label = hwmon_name + "_" + prefix + idx;
            }

            int sid = power_label::detect_socket_id(label, {"socket", "package", "pkg", "skt", "cpu"});
            if (sid < 0) sid = get_device_socket(base_dir);
            if (sid >= 0 && !power_socket_in(sockets, sid)) continue;

            PowerChannelInfo ch;
            ch.path = avg_path;
            ch.name = label;
            ch.backend = PowerBackendType::HWMON;
            ch.socket_id = sid;
            ch.readable = true;
            ch.is_energy_counter = is_energy;
            ch.metric_class = classify_hwmon_label(label);

            if (is_energy) {
                double max_uj = 0.0;
                if (file_utils::read_double_file(base_dir + "/energy" + idx + "_max", max_uj)) {
                    ch.max_range_uj = max_uj;
                }
            } else {
                seen_power_indices.insert(idx);
            }

            channels_.push_back(ch);
        }

        rewinddir(base);
        const std::string in_suffix = "_input";
        while ((sent = readdir(base)) != nullptr) {
            std::string fname = sent->d_name;
            if (fname.size() < 3 + in_suffix.size()) continue;
            if (fname.compare(0, 2, "in") != 0) continue;
            if (fname.compare(fname.size() - in_suffix.size(), in_suffix.size(), in_suffix) != 0) continue;

            std::string idx = fname.substr(2, fname.size() - 2 - in_suffix.size());
            if (idx.empty()) continue;
            bool digits_only = true;
            for (char c : idx) {
                if (!std::isdigit(static_cast<unsigned char>(c))) { digits_only = false; break; }
            }
            if (!digits_only) continue;

            if (seen_power_indices.count(idx)) continue;

            std::string in_path = base_dir + "/" + fname;
            std::string curr_path = base_dir + "/curr" + idx + "_input";
            if (access(in_path.c_str(), R_OK) != 0) continue;
            if (access(curr_path.c_str(), R_OK) != 0) continue;

            double v_mv = 0.0;
            double i_ma = 0.0;
            if (!file_utils::read_double_file(in_path, v_mv)) continue;
            if (!file_utils::read_double_file(curr_path, i_ma)) continue;

            std::string label;
            file_utils::read_first_line(base_dir + "/in" + idx + "_label", label);
            if (label.empty()) {
                label = hwmon_name + "_in" + idx;
            }

            int sid = power_label::detect_socket_id(label, {"socket", "package", "pkg", "skt", "cpu"});
            if (sid < 0) sid = get_device_socket(base_dir);
            if (sid >= 0 && !power_socket_in(sockets, sid)) continue;

            PowerChannelInfo ch;
            ch.path = in_path;
            ch.path_aux = curr_path;
            ch.name = label;
            ch.backend = PowerBackendType::HWMON;
            ch.socket_id = sid;
            ch.readable = true;
            ch.is_energy_counter = false;
            ch.metric_class = classify_hwmon_label(label);

            channels_.push_back(ch);
        }
        closedir(base);
    }
    closedir(root);

    return channels_;
}

bool HwmonBackend::read_power_snapshot(std::map<std::string, double>& snapshot) {
    snapshot.clear();
    bool any = false;
    for (const auto& ch : channels_) {
        if (ch.is_energy_counter) continue;

        double watts = 0.0;
        if (!ch.path_aux.empty()) {
            double v_mv = 0.0;
            double i_ma = 0.0;
            if (!file_utils::read_double_file(ch.path, v_mv)) continue;
            if (!file_utils::read_double_file(ch.path_aux, i_ma)) continue;
            watts = (v_mv * i_ma) / 1.0e6;
        } else {
            double uw = 0.0;
            if (!file_utils::read_double_file(ch.path, uw)) continue;
            watts = uw / 1.0e6;
        }
        snapshot[ch.path] = watts;
        any = true;
    }
    return any;
}

bool HwmonBackend::read_energy_snapshot(std::map<std::string, double>& snapshot) {
    snapshot.clear();
    bool any = false;
    for (const auto& ch : channels_) {
        if (!ch.is_energy_counter) continue;
        double uj = 0.0;
        if (file_utils::read_double_file(ch.path, uj)) {
            snapshot[ch.path] = uj / 1e6; // Convert to Joules
            any = true;
        }
    }
    return any;
}
