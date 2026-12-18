/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef PROFILER_CONFIG_H
#define PROFILER_CONFIG_H

#include <string>
#include <vector>
#include <set>
#include "architecture/BandwidthCounterStrategy.h"

/**
 * @file ProfilerConfig.h
 * @brief Configuration helpers for the `mess-profiler` frontend.
 */

/** @brief Profiling backends supported by `mess-profiler`. */
enum class ProfilerBackend {
    AUTO,
    PERF_EVENT,
    PERF_STAT,
    LIKWID,
    VTUNE,
    IMC,
    UPROF
};

/**
 * @brief Parsed configuration for one profiler invocation.
 */
struct ProfilerConfig {
    std::string sampling_interval_str;
    std::string output_file;
    std::vector<std::string> command_args;
    
    bool dry_run = false;
    bool system_wide = false;
    bool verbose = false;
    bool csv_output = true;
    bool profet_mode = false;
    
    pid_t target_pid = -1;
    
    std::set<int> cpu_list;
    std::set<int> mem_nodes;
    
    bool auto_detect_binding = true;
    
    int verbosity = 0;
    
    ProfilerBackend backend = ProfilerBackend::AUTO;
    std::vector<std::string> profet_counters;
    
    double sampling_interval_ms() const;
    bool has_sampling() const { return !sampling_interval_str.empty(); }
    std::string get_command_string() const;
};

int parse_time_to_ms(const std::string& time_str);

std::set<int> parse_cpu_list_arg(const std::string& arg);
std::set<int> parse_node_list_arg(const std::string& arg);

std::string get_counter_unit_description(CounterType type, int cache_line_size);
std::string get_raw_read_header(CounterType type, int cache_line_size);
std::string get_raw_write_header(CounterType type, int cache_line_size);

void print_profiler_help(const char* prog_name);

#endif
