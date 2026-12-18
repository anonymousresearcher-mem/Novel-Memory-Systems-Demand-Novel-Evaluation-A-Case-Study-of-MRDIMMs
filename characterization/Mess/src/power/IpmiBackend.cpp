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
#include "utils/StringUtils.h"

#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <unistd.h>
#include <sys/stat.h>

namespace {

bool parse_first_double(const std::string& s, double& out) {
    const char* p = s.c_str();
    while (*p) {
        if (*p == '+' || *p == '-' || std::isdigit(static_cast<unsigned char>(*p)) || *p == '.') {
            char* endp = nullptr;
            double v = std::strtod(p, &endp);
            if (endp != p) {
                out = v;
                return true;
            }
            p = endp;
            continue;
        }
        p++;
    }
    return false;
}

int detect_ipmi_socket_id(const std::string& name) {
    std::string lower = name;
    for (auto& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    auto find_number_after = [&](const char* keyword) -> int {
        std::string kw = keyword;
        for (auto& c : kw) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        size_t pos = lower.find(kw);
        if (pos == std::string::npos) return -1;
        size_t q = pos + kw.size();
        int hops = 0;
        while (q < lower.size() && !std::isdigit(static_cast<unsigned char>(lower[q])) && hops < 10) {
            if (std::isalpha(static_cast<unsigned char>(lower[q]))) return -1;
            q++;
            hops++;
        }
        if (q < lower.size() && std::isdigit(static_cast<unsigned char>(lower[q]))) {
            return static_cast<int>(std::strtol(lower.c_str() + q, nullptr, 10));
        }
        return -1;
    };

    int cpu_idx = find_number_after("cpu");
    if (cpu_idx >= 1) return cpu_idx - 1;
    if (cpu_idx == 0) return 0;

    int sid = find_number_after("socket");
    if (sid >= 0) return sid;
    sid = find_number_after("package");
    if (sid >= 0) return sid;
    sid = find_number_after("pkg");
    if (sid >= 0) return sid;

    return -1;
}

bool is_cpu_power_sensor(const std::string& name) {
    if (!string_utils::contains_ci(name, "cpu") || !string_utils::contains_ci(name, "power")) return false;
    if (string_utils::contains_ci(name, "cap")) return false;
    if (string_utils::contains_ci(name, "energy")) return false;
    if (string_utils::contains_ci(name, "vr")) return false;
    return true;
}

bool is_memory_power_sensor(const std::string& name) {
    if (!(string_utils::contains_ci(name, "dimm") || string_utils::contains_ci(name, "dram") || string_utils::contains_ci(name, "memory")))
        return false;
    if (!string_utils::contains_ci(name, "power")) return false;
    if (string_utils::contains_ci(name, "cap")) return false;
    if (string_utils::contains_ci(name, "energy")) return false;
    return true;
}

bool is_psu_input_power_sensor(const std::string& name) {
    return string_utils::contains_ci(name, "psu") && string_utils::contains_ci(name, "input") && string_utils::contains_ci(name, "power");
}

bool is_psu_energy_sensor(const std::string& name) {
    return string_utils::contains_ci(name, "psu") && string_utils::contains_ci(name, "energy");
}

bool is_cpu_energy_sensor(const std::string& name) {
    if (!string_utils::contains_ci(name, "cpu")) return false;
    if (!string_utils::contains_ci(name, "energy")) return false;
    if (string_utils::contains_ci(name, "cap")) return false;
    return true;
}

bool is_memory_energy_sensor(const std::string& name) {
    if (!(string_utils::contains_ci(name, "dimm") || string_utils::contains_ci(name, "dram") || string_utils::contains_ci(name, "memory")))
        return false;
    if (!string_utils::contains_ci(name, "energy")) return false;
    if (string_utils::contains_ci(name, "cap")) return false;
    return true;
}

bool executable_in_path(const char* exe) {
    const char* path_env = std::getenv("PATH");
    if (!path_env) return false;
    std::string path_str = path_env;
    std::istringstream ss(path_str);
    std::string dir;
    while (std::getline(ss, dir, ':')) {
        std::string full = dir + "/" + exe;
        if (access(full.c_str(), X_OK) == 0) return true;
    }
    return false;
}

}

bool IpmiBackend::ensure_cache() {
    struct stat st;
    if (stat(SDR_CACHE_PATH, &st) == 0) return true;
    return rebuild_cache();
}

bool IpmiBackend::rebuild_cache() {
    std::string cmd = std::string("ipmitool sdr dump ") + SDR_CACHE_PATH + " 2>/dev/null";
    int rc = system(cmd.c_str());
    return rc == 0;
}

std::vector<PowerChannelInfo> IpmiBackend::discover(const std::vector<int>& sockets) {
    std::vector<PowerChannelInfo> channels;
    if (sockets.empty()) return channels;

    if (!executable_in_path("ipmitool")) return channels;
    if (!ensure_cache()) return channels;

    std::string cmd = std::string("ipmitool -I open -S ") + SDR_CACHE_PATH + " sdr list 2>/dev/null";
    FILE* fp = popen(cmd.c_str(), "r");
    if (!fp) return channels;

    char line[1024];
    while (fgets(line, sizeof(line), fp)) {
        std::string sline = line;
        if (!string_utils::contains_ci(sline, "power") && !string_utils::contains_ci(sline, "watt")
            && !string_utils::contains_ci(sline, "energy") && !string_utils::contains_ci(sline, "joule")) continue;

        std::string copy = sline;
        size_t p1 = copy.find('|');
        if (p1 == std::string::npos) continue;
        size_t p2 = copy.find('|', p1 + 1);

        std::string name = string_utils::trim(copy.substr(0, p1));
        std::string value_unit = (p1 + 1 < copy.size()) ? string_utils::trim(copy.substr(p1 + 1, (p2 != std::string::npos ? p2 - p1 - 1 : std::string::npos))) : "";

        double v = 0.0;
        if (!parse_first_double(value_unit, v)) continue;

        bool watts_like = false;
        bool joules_like = false;
        if (string_utils::contains_ci(value_unit, "watt")) watts_like = true;
        if (string_utils::contains_ci(name, "power")) watts_like = true;
        if (string_utils::contains_ci(value_unit, "joule")) joules_like = true;
        if (string_utils::contains_ci(name, "energy")) joules_like = true;
        if (!watts_like && !joules_like) continue;

        int sid = detect_ipmi_socket_id(name);

        if (is_psu_input_power_sensor(name)) {
            PowerChannelInfo ch;
            ch.path = "ipmi:" + name;
            ch.name = name;
            ch.backend = PowerBackendType::IPMI;
            ch.socket_id = -1;
            ch.readable = true;
            ch.metric_class = PowerMetricClass::SYSTEM;
            channels.push_back(ch);
            continue;
        }

        if (is_psu_energy_sensor(name)) {
            PowerChannelInfo ch;
            ch.path = "ipmi:" + name;
            ch.name = name;
            ch.backend = PowerBackendType::IPMI;
            ch.socket_id = -1;
            ch.readable = true;
            ch.is_energy_counter = true;
            ch.metric_class = PowerMetricClass::SYSTEM;
            channels.push_back(ch);
            continue;
        }

        if (is_cpu_power_sensor(name)) {
            if (sid < 0 || power_socket_in(sockets, sid)) {
                PowerChannelInfo ch;
                ch.path = "ipmi:" + name;
                ch.name = name;
                ch.backend = PowerBackendType::IPMI;
                ch.socket_id = sid;
                ch.readable = true;
                ch.metric_class = PowerMetricClass::CPU;
                channels.push_back(ch);
            }
            continue;
        }

        if (is_cpu_energy_sensor(name)) {
            if (sid < 0 || power_socket_in(sockets, sid)) {
                PowerChannelInfo ch;
                ch.path = "ipmi:" + name;
                ch.name = name;
                ch.backend = PowerBackendType::IPMI;
                ch.socket_id = sid;
                ch.readable = true;
                ch.is_energy_counter = true;
                ch.metric_class = PowerMetricClass::CPU;
                channels.push_back(ch);
            }
            continue;
        }

        if (is_memory_power_sensor(name)) {
            if (sid < 0 || power_socket_in(sockets, sid)) {
                PowerChannelInfo ch;
                ch.path = "ipmi:" + name;
                ch.name = name;
                ch.backend = PowerBackendType::IPMI;
                ch.socket_id = sid;
                ch.readable = true;
                ch.metric_class = PowerMetricClass::MEMORY;
                channels.push_back(ch);
            }
            continue;
        }

        if (is_memory_energy_sensor(name)) {
            if (sid < 0 || power_socket_in(sockets, sid)) {
                PowerChannelInfo ch;
                ch.path = "ipmi:" + name;
                ch.name = name;
                ch.backend = PowerBackendType::IPMI;
                ch.socket_id = sid;
                ch.readable = true;
                ch.is_energy_counter = true;
                ch.metric_class = PowerMetricClass::MEMORY;
                channels.push_back(ch);
            }
            continue;
        }
    }

    pclose(fp);

    sensor_names_.clear();
    for (const auto& ch : channels) {
        if (!ch.is_energy_counter) {
            sensor_names_.push_back(ch.name);
        }
    }

    return channels;
}

void IpmiBackend::set_sensor_names(const std::vector<std::string>& names) {
    sensor_names_ = names;
}

void IpmiBackend::add_sensor_names(const std::vector<std::string>& names) {
    sensor_names_.insert(sensor_names_.end(), names.begin(), names.end());
}

bool IpmiBackend::run_snapshot() {
    std::string cmd = std::string("ipmitool -I open -S ") + SDR_CACHE_PATH + " sensor reading";
    for (const auto& name : sensor_names_) {
        cmd += " \"" + name + "\"";
    }
    cmd += " 2>&1";

    FILE* fp = popen(cmd.c_str(), "r");
    if (!fp) return false;

    std::map<std::string, double> snapshot;
    bool has_error = false;
    char line[1024];
    while (fgets(line, sizeof(line), fp)) {
        std::string sline = line;
        if (string_utils::contains_ci(sline, "error") || string_utils::contains_ci(sline, "fail") ||
            string_utils::contains_ci(sline, "unable")) {
            has_error = true;
            continue;
        }
        size_t sep = sline.find('|');
        if (sep == std::string::npos) continue;

        std::string name = string_utils::trim(sline.substr(0, sep));
        std::string value_str = string_utils::trim(sline.substr(sep + 1));

        double v = 0.0;
        if (!parse_first_double(value_str, v)) continue;

        snapshot["ipmi:" + name] = v;
    }
    pclose(fp);

    if (has_error || snapshot.empty()) return false;

    last_snapshot_ = snapshot;
    has_snapshot_ = true;
    return true;
}

void IpmiBackend::take_snapshot() {
    if (sensor_names_.empty()) return;
    ensure_cache();

    auto t0 = std::chrono::steady_clock::now();
    bool ok = run_snapshot();
    auto t1 = std::chrono::steady_clock::now();
    double elapsed = std::chrono::duration<double>(t1 - t0).count();

    bool needs_retry = false;
    if (!ok) {
        needs_retry = true;
    } else if (snapshot_count_ > 0) {
        double avg = total_snapshot_time_ / snapshot_count_;
        if (elapsed > avg * TIMING_DEVIATION_FACTOR) {
            needs_retry = true;
        }
    }

    if (needs_retry) {
        rebuild_cache();
        t0 = std::chrono::steady_clock::now();
        ok = run_snapshot();
        t1 = std::chrono::steady_clock::now();
        elapsed = std::chrono::duration<double>(t1 - t0).count();
    }

    if (ok) {
        total_snapshot_time_ += elapsed;
        snapshot_count_++;
    }
}

bool IpmiBackend::read_power_snapshot(std::map<std::string, double>& snapshot) {
    snapshot.clear();
    if (!has_snapshot_) return false;
    snapshot = last_snapshot_;
    return true;
}

bool IpmiBackend::read_energy_snapshot(std::map<std::string, double>& snapshot) {
    snapshot.clear();
    return false;
}
