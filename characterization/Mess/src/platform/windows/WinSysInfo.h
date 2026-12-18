/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef PLATFORM_WINDOWS_WINSYSINFO_H
#define PLATFORM_WINDOWS_WINSYSINFO_H

#include "SystemInfo.h"

#include <windows.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace platform {
namespace win {

struct LogicalCpu {
    int  id = 0;
    WORD group = 0;
    int  bit = 0;
    int  core_id = -1;
    int  package = -1;
    int  numa_node = -1;
    BYTE efficiency = 0;
    bool is_smt_sibling = false;
};

struct HybridInfo {
    int  performance_cores = 0;
    int  efficiency_cores = 0;
    bool is_hybrid = false;
};

struct WinTopology {
    std::vector<LogicalCpu> cpus;
    std::map<int, size_t> by_flat_id;
    int packages = 0;
    int numa_nodes = 0;
    int physical_cores = 0;
    HybridInfo hybrid;
    std::map<int, std::map<int, si_cache>> caches;
    bool multi_group = false;
};

WinTopology detect_topology();

struct MemoryDevice {
    uint32_t    size_mb = 0;
    uint16_t    speed_mts = 0;
    uint16_t    configured_mts = 0;
    uint8_t     memory_type = 0;
    uint16_t    data_width_bits = 0;
    std::string device_locator;
    std::string bank_locator;
};

std::vector<MemoryDevice> read_smbios_memory_devices();
const char* smbios_memory_type_name(uint8_t type);
std::string channel_key(const std::string& device, const std::string& bank);

}
}

#endif // PLATFORM_WINDOWS_WINSYSINFO_H
