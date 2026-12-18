/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef UTILS_H
#define UTILS_H

#include <string>
#include <map>
#include <set>
#include <vector>
#include <cstdlib>
#include <cstdio>
#include "platform/Process.h"
#include "architecture/BandwidthCounterStrategy.h"
#include "SystemDetection.h"
#include <filesystem>
#include "utils/CpuTopology.h"

/**
 * @file Utils.h
 * @brief Shared helpers for command execution, topology discovery, templates, and calibration.
 */

inline bool run_command_success(const char* cmd) {
    return platform::run_command_success(cmd);
}

inline bool run_command_success(const std::string& cmd) {
    return platform::run_command_success(cmd);
}

inline bool pclose_success(FILE* stream) {
    return platform::close_pipe_success(stream);
}

std::map<int, CpuTopology> get_cpu_topology();
std::map<int, std::set<int>> get_socket_to_nodes_map(const std::map<int, CpuTopology>& topo);

std::filesystem::path get_executable_path();
std::filesystem::path get_project_root();

bool numa_node_has_memory(int node);
std::vector<int> get_allowed_cpus();
std::pair<int, int> find_ptr_chase_cpu();
std::vector<int> select_worker_cpus(int requested_count, int reserved_cpu);
bool is_a64fx_system();
void ensure_a64fx_pmu_available();
int get_default_traffic_gen_cores(const system_info& info);

/** @brief Lazily initialized cache of tool availability and topology helpers. */
struct SystemToolsCache {
    bool have_taskset;
    bool have_numactl;
    bool have_srun;
    bool have_mpirun;
    std::map<int, CpuTopology> cpu_topology;
    int ptr_chase_cpu;
    int ptr_chase_node;
    bool initialized;

    static SystemToolsCache& instance();
    void init();

private:
    SystemToolsCache() : have_taskset(false), have_numactl(false), have_srun(false), have_mpirun(false), ptr_chase_cpu(0), ptr_chase_node(0), initialized(false) {}
};

#ifndef USE_MPI_SPAWN
#define USE_MPI_SPAWN 0
#endif

std::string read_template(const std::string& filename);
std::string replace_template_variables(const std::string& template_content, 
                                      const std::map<std::string, std::string>& replacements);

int get_numa_node_of_cpu(int cpu);
struct BenchmarkConfig;
bool resolve_traffic_gen_core_list(int requested, const std::vector<std::string>& explicit_cores, std::vector<std::string>& cores, bool reserve_ptr_chase = true);
int get_traffic_gen_worker_count(const BenchmarkConfig& config, const system_info& info);
void append_gpu_workload_config_to_plotter(const std::filesystem::path& path, const BenchmarkConfig& config);
void append_memory_config_to_plotter(const std::filesystem::path& plotter_path, const CPUCapabilities& caps, const std::string& binding_type, double tlb_ns, int cache_line_size, int worker_cores,
    int multisequential_cores, int random_cores,
    double upi_scaling_factor = 0.0, double page_walk_lat_ns = -1.0, const GPUCapabilities* gpu_caps = nullptr);

/**
 * @brief Per-NUMA-node memory characterization, derived from HMAT/sysfs/daxctl.
 *
 */
struct NumaNodeMemoryInfo {
    int id = -1;
    long long mem_total_bytes = 0;
    bool has_cpus = false;
    bool is_dax_backed = false;
    long long read_bandwidth_mb_s = 0;
    long long read_latency_ns = 0;
    std::string memory_type;
};

/**
 * @brief Discover every NUMA node and classify it as DDR/HBM/CXL/PMEM/UNKNOWN.
 * *
 * @param cpu_model Optional CPU model string used purely to choose the
 *                  technology generation when bandwidth alone cannot.
 */
std::map<int, NumaNodeMemoryInfo> detect_numa_memory_info(const std::string& cpu_model = "",
                                                          bool has_onpackage_hbm = false);

bool memory_type_matches(const std::string& memory_type, const std::string& family);
std::string summarize_numa_memory_type_for_nodes(const std::map<int, NumaNodeMemoryInfo>& numa_memory,
                                                 const std::vector<int>& nodes,
                                                 const std::string& fallback = "");
bool numa_nodes_target_cxl_or_pmem(const std::map<int, NumaNodeMemoryInfo>& numa_memory,
                                   const std::vector<int>& nodes);

/** @brief Results of the TLB calibration step used by latency correction. */
struct TLBMeasurement {
    double latency_ns = 0.0;
    int cache_line_size = 0;
};

TLBMeasurement measure_and_set_tlb_latency(int attempt = 1);
int get_cache_line_size();

int calculate_shift_amount(uint64_t array_elements);

uint64_t calculate_traffic_gen_array_size(uint64_t l3_size_bytes);

#endif
