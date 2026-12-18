/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "platform/Sys.h"

#include "WinSysInfo.h"

#include <windows.h>
#include <cpuid.h>
#include <cstring>
#include <string>

namespace platform {

// Not GetSystemInfo().dwNumberOfProcessors, which saturates at 64.
int online_cpu_count() {
    const DWORD n = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    return (n > 0) ? static_cast<int>(n) : 0;
}

long page_size() {
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    return (si.dwPageSize > 0) ? static_cast<long>(si.dwPageSize) : 0;
}

// Flat ids, group * 64 + bit, which is what PinSpec::cpu means.
std::vector<CpuPlacement> cpu_placements() {
    const win::WinTopology topo = win::detect_topology();

    std::vector<CpuPlacement> out;
    out.reserve(topo.cpus.size());
    for (const win::LogicalCpu& cpu : topo.cpus) {
        CpuPlacement p;
        p.cpu       = cpu.id;
        p.numa_node = (cpu.numa_node >= 0) ? cpu.numa_node : 0;
        p.package   = (cpu.package   >= 0) ? cpu.package   : 0;
        p.core_id   = (cpu.core_id   >= 0) ? cpu.core_id   : cpu.id;
        out.push_back(p);
    }
    return out;
}


bool large_pages_available() {
    if (GetLargePageMinimum() == 0) {
        return false;
    }

    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return false;
    }

    LUID luid{};
    if (!LookupPrivilegeValueW(nullptr, L"SeLockMemoryPrivilege", &luid)) {
        CloseHandle(token);
        return false;
    }

    DWORD needed = 0;
    GetTokenInformation(token, TokenPrivileges, nullptr, 0, &needed);
    if (needed == 0) {
        CloseHandle(token);
        return false;
    }

    std::vector<unsigned char> buffer(needed);
    if (!GetTokenInformation(token, TokenPrivileges, buffer.data(), needed, &needed)) {
        CloseHandle(token);
        return false;
    }
    CloseHandle(token);

    const TOKEN_PRIVILEGES* privileges =
        reinterpret_cast<const TOKEN_PRIVILEGES*>(buffer.data());
    for (DWORD i = 0; i < privileges->PrivilegeCount; ++i) {
        const LUID& held = privileges->Privileges[i].Luid;
        if (held.LowPart == luid.LowPart && held.HighPart == luid.HighPart) {
            return true;
        }
    }
    return false;
}

bool cpu_is_amd() {
    unsigned a = 0, b = 0, c = 0, d = 0;
    if (!__get_cpuid(0, &a, &b, &c, &d)) return false;
    char vendor[13] = {};
    std::memcpy(vendor + 0, &b, 4);
    std::memcpy(vendor + 4, &d, 4);
    std::memcpy(vendor + 8, &c, 4);
    return std::string(vendor) == "AuthenticAMD";
}

SleepInhibitor::SleepInhibitor() {}

SleepInhibitor::~SleepInhibitor() {}

}
