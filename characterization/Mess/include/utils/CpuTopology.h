/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef UTILS_CPU_TOPOLOGY_H
#define UTILS_CPU_TOPOLOGY_H

#include <map>
#include <vector>
#include <set>
#include <string>

struct CpuTopology {
    int node;
    int socket;
    int core_id;
};

namespace cpu_topology {

// One worker per physical core on the reserved CPU's socket (or the first
// allowed CPU's socket), restricted to the allocation and excluding the reserved
// physical core. Socket IDs need not be zero-based or contiguous.
std::vector<int> select_workers_on_socket(const std::map<int, CpuTopology>& topology,
                                         const std::vector<int>& allowed,
                                         int requested_count, int reserved_cpu);


std::string cpu_path(int cpu);

std::string node_path(int node);

int numa_node_of(int cpu);

int physical_package_id(int cpu);

int distance(int src_node, int dst_node);

int socket_of_node(int node);

int socket_of_memory_node(int node);
int socket_index(int cpu);
int socket_index_of_memory_node(int node);

std::set<int> list_nodes(int max_index = 64);

std::set<int> nodes_for_cpus(const std::set<int>& cpus);

bool is_remote(int cpu, int mem_node);

}

#endif
