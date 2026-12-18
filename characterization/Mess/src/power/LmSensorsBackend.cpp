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
#include "utils/SubprocessCapture.h"
#include "utils/StringUtils.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <sstream>
#include <string>
#include <sys/utsname.h>
#include <unistd.h>

namespace {

struct SensorReading {
    std::string label;
    double watts = 0.0;
    int socket_id = -1;
};

bool command_exists_ls(const char* exe) {
    const char* path_env = std::getenv("PATH");
    if (!path_env) return false;

    std::istringstream ss(path_env);
    std::string dir;
    while (std::getline(ss, dir, ':')) {
        if (dir.empty()) continue;
        std::string full = dir + "/" + exe;
        if (access(full.c_str(), X_OK) == 0) return true;
    }
    return false;
}

bool is_powerpc_machine_ls() {
    struct utsname uts;
    if (uname(&uts) != 0) return false;
    std::string machine = string_utils::to_lower(uts.machine);
    return machine.find("ppc") != std::string::npos || machine.find("powerpc") != std::string::npos;
}

bool parse_watts_from_line_ls(const std::string& line, double& watts) {
    const char* p = line.c_str();
    while (*p) {
        if (*p == '+' || *p == '-' || std::isdigit(static_cast<unsigned char>(*p)) || *p == '.') {
            char* endp = nullptr;
            double value = std::strtod(p, &endp);
            if (endp != p) {
                const char* q = endp;
                while (*q && std::isspace(static_cast<unsigned char>(*q))) q++;
                if (*q == 'W' || *q == 'w') {
                    watts = value;
                    return true;
                }
                p = endp;
                continue;
            }
        }
        p++;
    }
    return false;
}

std::string extract_label_ls(const std::string& line) {
    size_t colon = line.find(':');
    if (colon != std::string::npos) {
        return string_utils::trim(line.substr(0, colon));
    }
    return string_utils::trim(line);
}

bool collect_sensor_readings_ls(std::vector<SensorReading>& readings) {
    readings.clear();

    // `sensors` can stall for many seconds on a broken hwmon node — the
    // timeout is the whole point of routing this through the hardened
    // subprocess helper instead of plain popen.
    subprocess::Options opts;
    opts.timeout          = std::chrono::seconds(15);
    opts.max_output_bytes = 65536;
    const std::string output = subprocess::run_shell("sensors 2>/dev/null", opts);

    std::istringstream stream(output);
    std::string raw_line;
    while (std::getline(stream, raw_line)) {
        std::string line = string_utils::trim(raw_line);
        if (line.empty()) continue;
        if (!string_utils::contains_ci(line, "memory")) continue;

        double watts = 0.0;
        if (!parse_watts_from_line_ls(line, watts)) continue;

        SensorReading reading;
        reading.label     = extract_label_ls(line);
        reading.watts     = watts;
        reading.socket_id = power_label::detect_socket_id(reading.label, {"socket", "package", "pkg", "cpu"});
        readings.push_back(reading);
    }

    return !readings.empty();
}

}

std::vector<PowerChannelInfo> LmSensorsBackend::discover(const std::vector<int>& sockets) {
    channels_.clear();

    if (!is_powerpc_machine_ls()) return channels_;
    if (!command_exists_ls("sensors")) return channels_;

    std::vector<SensorReading> readings;
    if (!collect_sensor_readings_ls(readings)) return channels_;

    bool has_socket_aware = false;
    for (const auto& reading : readings) {
        if (reading.socket_id >= 0) {
            has_socket_aware = true;
            break;
        }
    }

    if (sockets.empty() || (!has_socket_aware && !power_socket_in(sockets, 0))) {
        return channels_;
    }

    int synthetic_index = 0;
    for (const auto& reading : readings) {
        if (has_socket_aware && !power_socket_in(sockets, reading.socket_id)) continue;
        if (!has_socket_aware && !channels_.empty()) break;

        PowerChannelInfo ch;
        ch.path = "lm-sensors:" + std::to_string(synthetic_index++);
        ch.name = reading.label;
        ch.metric_class = PowerMetricClass::MEMORY;
        ch.backend = PowerBackendType::LM_SENSORS;
        ch.socket_id = reading.socket_id;
        ch.readable = true;
        channels_.push_back(ch);
    }

    return channels_;
}

bool LmSensorsBackend::read_energy_snapshot(std::map<std::string, double>& snapshot) {
    snapshot.clear();
    return false;
}

bool LmSensorsBackend::read_power_snapshot(std::map<std::string, double>& snapshot) {
    snapshot.clear();
    if (channels_.empty()) return false;

    std::vector<SensorReading> readings;
    if (!collect_sensor_readings_ls(readings)) return false;

    for (const auto& ch : channels_) {
        auto it = std::find_if(readings.begin(), readings.end(),
            [&](const SensorReading& reading) { return reading.label == ch.name; });
        if (it != readings.end()) {
            snapshot[ch.path] = it->watts;
        }
    }

    return !snapshot.empty();
}
