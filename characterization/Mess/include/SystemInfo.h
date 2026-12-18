/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef SYSTEM_INFO_H
#define SYSTEM_INFO_H

#include <cstddef>
#include <cstdint>
#include <string>

/**
 * @file SystemInfo.h
 * @brief Low-level C-style topology and memory information structures.
 */

#define SI_MAX_SOCKETS 8
#define SI_MAX_NUMA_NODES 32
#define SI_MAX_CACHE_LEVELS 4

/** @brief Cache types reported by @ref system_info_detect. */
enum class si_cache_type {
    UNIFIED,
    INSTRUCTION,
    DATA,
    TRACE
};

/** @brief Describes one cache level discovered for a socket. */
struct si_cache {
    si_cache_type type;
    int level;
    long long size_bytes;
    int line_size_bytes;
};

/** @brief Describes one physical socket. */
struct si_socket {
    int id;
    int core_count;

    int cache_count;
    si_cache caches[SI_MAX_CACHE_LEVELS];

    long long mem_total_bytes;
    int mem_channels;
};

/** @brief Describes one NUMA node. */
struct si_numa_node {
    int id;
    long long mem_total_bytes;
    /** @brief Detected memory technology for this node (e.g. "DDR5", "HBM2E", "CXL", "PMEM", "UNKNOWN"). */
    char memory_type[16];
    /** @brief Whether at least one CPU is attached to this node. */
    int has_cpus;
    /** @brief Whether this node is backed by a DAX device (HBM in flat mode, CXL, PMEM). */
    int is_dax_backed;
    /** @brief HMAT read bandwidth in MB/s (0 if unavailable). */
    long long read_bandwidth_mb_s;
    /** @brief HMAT read latency in nanoseconds (0 if unavailable). */
    long long read_latency_ns;
};

/** @brief Aggregated system information used as the raw input to capability normalization. */
struct system_info {
    char os_name[64];
    char os_release[64];
    char os_version[128];
    char arch[64];
    char cpu_vendor[32];
    char cpu_model[128];

    int total_logical_cores;
    int total_physical_cores;

    long page_size;
    long long total_mem_bytes;
    char mem_technology[64];
    char mem_frequency[32];
    bool cpu_inferred;

    int performance_cores;
    int efficiency_cores;

    int socket_count;
    si_socket sockets[SI_MAX_SOCKETS];

    int numa_node_count;
    si_numa_node numa_nodes[SI_MAX_NUMA_NODES];
};

/**
 * @brief Fills a @ref system_info structure with detected host information.
 * @param out Destination structure.
 * @return `0` on success, non-zero on failure.
 */
int  system_info_detect(system_info *out);

bool cpu_has_onpackage_hbm(const std::string& cpu_model);

/**
 * @brief True for consumer desktop/laptop CPUs (Core i*, Ryzen, Celeron, ...).
 *
 * Their memory type/speed/channels are not encoded in the model number and can
 * only be read from DMI (dmidecode), which needs root. Server SKUs return false.
 */
bool cpu_is_consumer(const std::string& cpu_model);

#endif
