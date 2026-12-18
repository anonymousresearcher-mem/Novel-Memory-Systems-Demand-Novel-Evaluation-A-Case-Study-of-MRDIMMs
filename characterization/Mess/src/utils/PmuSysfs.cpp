/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "utils/PmuSysfs.h"
#include "utils/FileUtils.h"

#include <algorithm>
#include <cctype>
#include <fstream>

#if defined(__linux__)
#include <unistd.h>
#endif

namespace pmu_sysfs {

namespace {

constexpr const char* kRoot = "/sys/bus/event_source/devices";

#if defined(__linux__)

bool has_only_digits(const std::string& s) {
    if (s.empty()) return false;
    for (char c : s) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    }
    return true;
}
#endif 

}

const char* root() {
    return kRoot;
}

std::string path(const std::string& pmu_name) {
    return std::string(kRoot) + "/" + pmu_name;
}

bool exists(const std::string& pmu_name) {
#if defined(__linux__)
    const std::string type_path = path(pmu_name) + "/type";
    return access(type_path.c_str(), F_OK) == 0;
#else
    (void)pmu_name;
    return false;
#endif
}

std::vector<std::string> list(std::function<bool(const std::string&)> filter) {
    std::vector<std::string> names;
#if defined(__linux__)
    file_utils::for_each_dir_entry(kRoot, [&](const std::string& name) {
        if (!filter || filter(name)) names.push_back(name);
    });
    std::sort(names.begin(), names.end());
#else
    (void)filter;
#endif
    return names;
}

std::vector<std::string> list_prefixed(const std::string& prefix) {
    std::vector<std::string> names;
#if defined(__linux__)
    const std::string needle = prefix + "_";
    file_utils::for_each_dir_entry(kRoot, [&](const std::string& name) {
        if (name.rfind(needle, 0) != 0) return;
        if (!has_only_digits(name.substr(needle.size()))) return;
        names.push_back(name);
    });
    std::sort(names.begin(), names.end());
#else
    (void)prefix;
#endif
    return names;
}

std::vector<std::string> enumerate_indexed(const std::string& prefix, int max_index) {
    std::vector<std::string> names;
#if defined(__linux__)
    for (int i = 0; i < max_index; ++i) {
        std::string candidate = prefix + "_" + std::to_string(i);
        if (exists(candidate)) {
            names.push_back(std::move(candidate));
        } else if (!names.empty()) {
            break;
        }

    }
#else
    (void)prefix;
    (void)max_index;
#endif
    return names;
}

bool read_type(const std::string& pmu_name, uint32_t& out) {
    std::ifstream f(path(pmu_name) + "/type");
    if (!f.is_open()) return false;
    f >> out;
    return f.good() || f.eof();
}

bool read_cpumask(const std::string& pmu_name, int& first_cpu) {
    std::ifstream f(path(pmu_name) + "/cpumask");
    if (!f.is_open()) return false;

    std::string line;
    if (!std::getline(f, line)) return false;

    const size_t pos = line.find_first_of(",-");
    const std::string head = (pos != std::string::npos) ? line.substr(0, pos) : line;

    try {
        first_cpu = std::stoi(head);
        return true;
    } catch (...) {
        return false;
    }
}

std::vector<std::string> list_events(const std::string& pmu_name,
                                     std::function<bool(const std::string&)> filter) {
    std::vector<std::string> events;
#if defined(__linux__)
    const std::string events_dir = path(pmu_name) + "/events";
    file_utils::for_each_dir_entry(events_dir, [&](const std::string& event_name) {
        if (filter && !filter(event_name)) return;
        events.push_back(pmu_name + "/" + event_name + "/");
    });
    std::sort(events.begin(), events.end());
#else
    (void)pmu_name;
    (void)filter;
#endif
    return events;
}

}
