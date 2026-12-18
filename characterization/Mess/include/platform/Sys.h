/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef PLATFORM_SYS_H
#define PLATFORM_SYS_H

#include <cstdint>
#include <vector>

namespace platform {

int online_cpu_count();
long page_size();

struct CpuPlacement {
    int cpu = -1;
    int numa_node = 0;
    int package = 0;
    int core_id = -1;
};

std::vector<CpuPlacement> cpu_placements();
bool large_pages_available();
bool cpu_is_amd();

class SleepInhibitor {
public:
    SleepInhibitor();
    ~SleepInhibitor();
    SleepInhibitor(const SleepInhibitor&) = delete;
    SleepInhibitor& operator=(const SleepInhibitor&) = delete;

private:
    uint32_t assertion_ = 0;
};

}

#endif // PLATFORM_SYS_H
