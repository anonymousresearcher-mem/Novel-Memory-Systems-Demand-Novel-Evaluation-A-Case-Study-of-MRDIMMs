/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef PROCESS_BINDING_H
#define PROCESS_BINDING_H

#include "platform/Process.h"

#include <vector>
#include <set>
#include <string>

/**
 * @file ProcessBinding.h
 * @brief Detection of CPU and NUMA bindings inherited by profiled applications.
 */

/**
 * @brief Normalized description of a process binding and its NUMA implications.
 */
struct ProcessBinding {
    std::set<int> allowed_cpus;
    std::set<int> allowed_mem_nodes;
    std::set<int> inferred_local_nodes;
    std::set<int> inferred_remote_nodes;
    
    bool is_cpu_bound = false;
    bool is_mem_bound = false;
    bool has_remote_access = false;
    
    std::string binding_source;
    
    std::string describe() const;
    std::vector<int> get_target_mem_nodes() const;
    int get_representative_cpu() const;
};

/**
 * @brief Reads CPU affinity and memory binding information from the current process or a target PID.
 */
class ProcessBindingDetector {
public:
    ProcessBindingDetector();
    
    ProcessBinding detect();
    ProcessBinding detect_for_pid(platform::ProcessId pid);
    
    static std::set<int> get_cpu_affinity_mask_for_pid(platform::ProcessId pid);
    
    static std::set<int> get_membind_nodes_for_pid(platform::ProcessId pid);
    
    static std::set<int> cpus_to_numa_nodes(const std::set<int>& cpus);
    static std::set<int> get_all_system_nodes();
    
    static bool is_remote_access(int cpu, int mem_node);
    
private:
    static std::set<int> parse_node_mask(const std::string& mask_str);
};

std::string format_cpu_set(const std::set<int>& cpus);
std::string format_node_set(const std::set<int>& nodes);

#endif
