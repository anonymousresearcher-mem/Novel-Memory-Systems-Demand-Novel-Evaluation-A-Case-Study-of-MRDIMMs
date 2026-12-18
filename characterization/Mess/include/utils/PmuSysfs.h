/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef UTILS_PMU_SYSFS_H
#define UTILS_PMU_SYSFS_H

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace pmu_sysfs {

const char* root();

std::string path(const std::string& pmu_name);

bool exists(const std::string& pmu_name);

std::vector<std::string> list(std::function<bool(const std::string&)> filter = {});

std::vector<std::string> list_prefixed(const std::string& prefix);

std::vector<std::string> enumerate_indexed(const std::string& prefix,
                                           int max_index = 64);

bool read_type(const std::string& pmu_name, uint32_t& out);

bool read_cpumask(const std::string& pmu_name, int& first_cpu);

std::vector<std::string> list_events(const std::string& pmu_name,
                                     std::function<bool(const std::string&)> filter = {});

}

#endif
