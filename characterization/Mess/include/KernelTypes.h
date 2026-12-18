/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef KERNEL_TYPES_H
#define KERNEL_TYPES_H

#include <cstdint>
#include <string>
#include <vector>

/**
 * @file KernelTypes.h
 * @brief Shared enums and configuration structs for traffic-generator kernel generation.
 */

// Make sure to read through the wiki before tuning any of these attributes!

/**
 * @brief Supported traffic generation modes.
 */
enum class ExecutionMode {
    MULTISEQUENTIAL,
    RANDOM,
    FLEX
};

/**
 * @brief ISA backends that can be targeted explicitly or selected automatically.
 */
enum class ISAMode {
    // Generic
    AUTO,

    // x86_64
    AVX512,
    AVX2,
    AVX,
    SSE2,
    SCALAR,

    // ARM64
    NEON_PAIR,
    NEON_NATIVE,
    SVE,
    SVE_MAX,
    SVE128,
    SVE256,
    SVE512,

    // RISC-V
    RVV1_0,
    RVV0_7,

    // POWERPC
    VSX,
    VMX
};

/**
 * @brief Address-generation policy used by generated load/store instructions.
 */
enum class AddressingPolicy {
    AUTO,
    POST_INCREMENT,
    INDEXED
};

/**
 * @brief Store expansion policy for one logical write step.
 */
enum class StoreLinePolicy {
    AUTO,
    ISA_NATIVE,
    CACHELINE_64B,
    CACHELINE_NATIVE
};

/**
 * @brief Low-level memory operation parameters for a generated kernel instance.
 */
struct KernelParameters {
    size_t array_size;
    double read_ratio;
    int stride;
    bool use_nontemporal;
};

/**
 * @brief Memory touched per GPU access: one line per warp, or one sector per thread; ignored by CPU generators.
 */
enum class GpuAccessGranularity {
    LINE,
    SECTOR
};

/** 
 * @brief Configuration for the sequential multi-ratio traffic generator.
 * 
 * Please refer to the official wiki for detailed documentation of each attribute:
 * (e.g., how ops_per_pause_block, ratio_granularity, and num_simd_registers affect the generation).
 */
struct KernelConfigMultiSeq {
    int ratio_granularity = 2;
    int ops_per_pause_block = 6;
    int total_ops = 100;
    
    int num_simd_registers = 30;
    
    ISAMode isa_mode = ISAMode::AUTO;
    AddressingPolicy addressing_policy = AddressingPolicy::AUTO;
    StoreLinePolicy store_line_policy = StoreLinePolicy::AUTO;
    bool enable_interleaving = true;
    bool use_nontemporal_stores = false;
    bool single_registers = true;
    GpuAccessGranularity granularity = GpuAccessGranularity::LINE;
    bool dependent_loads = true;
    bool full_sector_stores = false;

    // Internal generator-resolved value. 0 means "use ISA default width".
    int resolved_bytes_per_mem_op = 0;
    int resolved_cache_line_bytes = 0;

    bool apple_silicon = false;
};

/** 
 * @brief Configuration for the random-access traffic generator.
 * 
 * Please refer to the official wiki for detailed documentation of each attribute:
 * (e.g., how lcg_multiplier, num_simd_registers, and addressing_policy impact randomness and bandwidth).
 */
struct KernelConfigRand {
    int ratio_granularity = 2;
    int ops_per_pause_block = 6;
    int total_ops = 100;
    
    // LCG constants for random access
    uint64_t lcg_multiplier = 0x7FF319FAA77BE975ULL;
    uint64_t lcg_addend = 0x1ULL;
    uint64_t bit_mask_63 = 0x7FFFFFFFFFFFFFFFULL;
    
    ISAMode isa_mode = ISAMode::AUTO;
    AddressingPolicy addressing_policy = AddressingPolicy::AUTO;
    StoreLinePolicy store_line_policy = StoreLinePolicy::AUTO;
    GpuAccessGranularity granularity = GpuAccessGranularity::SECTOR;
    bool dependent_loads = false;
    bool full_sector_stores = false;
    bool use_nontemporal_stores = false;
    int num_simd_registers = 30;
    bool single_registers = true;

    // Internal generator-resolved value. 0 means "use ISA default width".
    int resolved_bytes_per_mem_op = 0;
    int resolved_cache_line_bytes = 0;
};

using KernelConfig = KernelConfigMultiSeq;

/**
 * @brief Architecture-specific template and capability metadata for code generation.
 */
struct ArchitectureConfig {
    std::string arch_name;
    std::string utils_multiseq_file;
    std::string utils_random_file;
    bool has_random;
    bool has_multisequential;
};

#endif
