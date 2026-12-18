/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef SYSTEM_DETECTION_H
#define SYSTEM_DETECTION_H

#include <string>
#include <vector>
#include <iostream>
#include <cstdint>

#include "SystemInfo.h"

/**
 * @file SystemDetection.h
 * @brief Host architecture and capability detection used to configure Mess automatically.
 */

/** @brief CPU architecture families recognized by Mess. */
enum class CPUArchitecture {
    X86_64,
    ARM64,
    POWERPC,
    RISCV64,
    UNKNOWN
};

/** @brief CPU vendors recognized by Mess. */
enum class CPUVendor {
    INTEL,
    AMD,
    ARM,
    APPLE,
    IBM,
    SIFIVE,
    UNKNOWN
};

/** @brief ISA extensions used to select kernel implementations. */
enum class ISAExtension {
    // x86
    AVX512,
    AVX2,
    AVX,
    SSE4_2,
    SSE4_1,
    SSSE3,
    SSE3,
    SSE2,
    SSE,

    // ARM
    NEON,
    SVE,
    SVE2,

    // RISC-V
    RVV1_0,
    RVV0_7,

    // PowerPC
    VSX,
    VMX,

    UNKNOWN
};

/**
 * @brief Normalized hardware capabilities derived from the host system.
 */
struct CPUCapabilities {
    CPUArchitecture arch;
    CPUVendor vendor;
    std::string model_name;
    int physical_cores;
    int logical_cores;
    int sockets;
    std::vector<ISAExtension> extensions;

    bool isA64FX() const { return model_name.find("A64FX") != std::string::npos; }

    bool isAppleSilicon() const {
        return arch == CPUArchitecture::ARM64 &&
               (vendor == CPUVendor::APPLE ||
                model_name.find("Apple") != std::string::npos);
    }

    bool hasOnPackageHBM() const;

    // Runtime vector lengths (when detectable).
    // 0 means unknown/unavailable.
    int sve_vector_bits = 0;
    int sve_max_vector_bits = 0;
    int rvv_vector_bits = 0;

    size_t l1d_size;
    size_t l1i_size;
    size_t l2_size;
    size_t l3_size;
    int cache_line_size_bytes = 0;

    size_t total_memory;
    int memory_channels;
    std::string memory_type;
    std::string memory_frequency;
    bool cpu_inferred;
    int bus_width;

    double upi_freq;
    int n_data_lanes;
    int flit_bit;
    int data_flit_bit;
    int n_upi_channels;

    double nvlink_bw_gb_s = 0.0;
};

struct GPUInfo {
    std::string name;
    size_t memory_bytes = 0;
    double max_mem_clock_mhz = 0.0;
    int bus_width_bits = 0;
    std::string compute_capability;
};

struct GPUCapabilities {
    bool has_gpu = false;
    std::vector<GPUInfo> gpus;
};

struct NvidiaPlatformInfo {
    std::string model;
    std::string compatible;

    bool has_nvidia_scf_pmu = false;

};

const NvidiaPlatformInfo& get_nvidia_platform_info();
bool has_nvidia_scf_pmu();

/**
 * @brief Detects hardware capabilities and exposes them in Mess's normalized format.
 */
/**
 * @brief Central component for querying and parsing hardware capabilities at runtime.
 * 
 * The `SystemDetector` relies on both generic OS abstractions (like `uname`) and OS-specific 
 * techniques (e.g., parsing `/proc/cpuinfo` or `/sys/devices/system/cpu/...` on Linux, `sysctl` on macOS)
 * to populate the `system_info` and `CPUCapabilities` structures. 
 * It identifies the architecture, vendor, cache hierarchy, SIMD extensions, and system topology, 
 * driving critical downstream decisions like ISA fallback and PMU counter selection.
 */
class SystemDetector {
private:
    system_info sys_info_;
    CPUCapabilities capabilities_;
    NvidiaPlatformInfo nvidia_platform_;
    GPUCapabilities gpu_capabilities_;

    bool detect_x86_capabilities();
    bool detect_arm_capabilities();
    bool detect_powerpc_capabilities();
    bool detect_riscv_capabilities();
    bool detect_gpu_capabilities();

public:
    SystemDetector();
    ~SystemDetector() = default;

    bool detect();
    const system_info& get_system_info() const { return sys_info_; }
    const CPUCapabilities& get_capabilities() const { return capabilities_; }
    const NvidiaPlatformInfo& get_nvidia_platform_info() const { return nvidia_platform_; }
    const GPUCapabilities& get_gpu_capabilities() const { return gpu_capabilities_; }

    void print(std::ostream& os, int verbosity) const;
};

#endif
