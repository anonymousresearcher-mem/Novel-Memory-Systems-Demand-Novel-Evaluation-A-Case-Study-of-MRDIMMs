/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef PROCESS_MANAGER_H
#define PROCESS_MANAGER_H

#include "BenchmarkConfig.h"
#include "SystemInfo.h"
#include "PtrchasePerfHelper.h"
#include "Utils.h"
#include "platform/Ipc.h"
#include "platform/Process.h"
#include <functional>
#include <string>
#include <vector>

/**
 * @file ProcessManager.h
 * @brief Lifecycle helpers for pointer-chase and traffic-generator subprocesses.
 */

/**
 * @brief Manages the dedicated pointer-chase subprocess used for latency measurements.
 */
/**
 * @brief Manages the lifecycle of the pointer chasing tool used for latency measurements.
 * 
 * If the benchmark is configured to use software pointer chasing instead of hardware instruction 
 * sampling (PEBS/SPE), this class manages the external `ptr_chase` binary. It establishes 
 * named pipes and semaphores to tightly coordinate start/stop boundaries between the traffic 
 * generator load and the latency probe.
 */
class PtrChaseProcessManager {
public:
    /** @brief Creates a pointer-chase manager for the active benchmark configuration. */
    PtrChaseProcessManager(const BenchmarkConfig& config);
    ~PtrChaseProcessManager();

    bool ensure_running();
    bool wait_for_ready(int timeout_seconds = 30);
    void cleanup();

    bool ensure_semaphores();
    void drain_done_sem();
    void drain_start_sem();

    platform::ProcessId pid() const { return ptr_chase_pid_; }

    platform::Semaphore& start_sem() { return ptrchase_start_sem_; }
    platform::Semaphore& done_sem() { return ptrchase_done_sem_; }
    const std::string& pipe_path() const { return pipe_path_; }

private:
    const BenchmarkConfig& config_;

    platform::ProcessId ptr_chase_pid_;
    platform::Semaphore ptrchase_start_sem_;
    platform::Semaphore ptrchase_done_sem_;

    std::string start_sem_name_;
    std::string done_sem_name_;
    std::string ready_flag_path_;
    std::string pipe_path_;
    std::string unique_id_;

#if defined(_WIN32)
    platform::ProcessGroup ptr_chase_group_;
#endif

    void generate_unique_names();
    bool launch_process();
};

/**
 * @brief Captures the outcome of preparing a traffic-generator launch.
 */
struct TrafficGenPreparation {
    platform::ProcessId pid = 0;
    bool reused_existing = false;
};

struct FlexCoreAssignment {
    std::vector<std::string> multiseq_cores;
    std::vector<std::string> random_cores;
};

/**
 * @brief Launches, reuses, and tears down traffic-generator subprocesses.
 */
/**
 * @brief Manages the lifecycle and state of background memory traffic generator processes.
 * 
 * The traffic generators are spawned as independent subprocesses that execute the generated 
 * inline assembly loops to saturate memory bandwidth. This manager handles compiling the kernel, 
 * pinning the threads to the correct cores/NUMA nodes, tracking their PIDs, and ensuring they 
 * remain active (via persistent mode) or are cleanly restarted between benchmark iterations.
 */
class TrafficGenProcessManager {
public:
    TrafficGenProcessManager(const BenchmarkConfig& config, const system_info& sys_info);
    ~TrafficGenProcessManager();

    bool prepare_traffic_gen(double ratio_pct,
                           int pause,
                           int traffic_gen_cores,
                           const std::vector<int>& traffic_gen_mem_nodes,
                           const std::string& traffic_gen_log_file,
                           TrafficGenPreparation& prep,
                           ExecutionMode mode = ExecutionMode::MULTISEQUENTIAL,
                           bool reuse_existing = false);

    bool relaunch_traffic_gen(double ratio_pct,
                         int pause,
                         int traffic_gen_cores,
                         const std::vector<int>& traffic_gen_mem_nodes,
                         const std::string& traffic_gen_log_file,
                         ExecutionMode mode = ExecutionMode::MULTISEQUENTIAL);

    bool is_traffic_gen_running(platform::ProcessId pid) const;
    void terminate_traffic_gen(platform::ProcessId pid);
    void kill_all_traffic_gen();

    bool wait_for_traffic_gen_ready(int timeout_seconds = 120);
    bool wait_for_traffic_gen_ready(int timeout_seconds, std::function<bool()> cancellation_requested);

    platform::ProcessId active_traffic_gen_pid() const { return active_traffic_gen_pid_; }
    std::vector<platform::ProcessId> traffic_gen_worker_pids() const;
    void set_flex_split(int split) { flex_split_ = split; }

private:
    const BenchmarkConfig& config_;
    const system_info& sys_info_;

    platform::ProcessId active_traffic_gen_pid_;

    bool persistent_traffic_gen_valid_;
    double persistent_ratio_pct_;
    int persistent_pause_;
    ExecutionMode persistent_mode_;
    int persistent_traffic_gen_cores_;
    uint64_t persistent_traffic_gen_array_elements_;
    int flex_split_;
    int persistent_flex_cores_ = -1;
    uint64_t persistent_flex_multiseq_array_elements_;
    uint64_t persistent_flex_random_array_elements_;
    std::vector<int> persistent_traffic_gen_mem_nodes_;

    bool launch_for_mode(ExecutionMode mode, double ratio_pct, int pause, int cores, const std::vector<int>& mem_nodes, const std::string& log_file, platform::ProcessId& out_pid);
    bool launch_single_mode(ExecutionMode mode, double ratio_pct, int pause, int cores, const std::vector<int>& mem_nodes, const std::string& log_file, platform::ProcessId& out_pid);
    bool launch_traffic_gen_flex(double ratio_pct, int pause, const FlexCoreAssignment& assignment, const std::vector<int>& mem_nodes, const std::string& log_file, platform::ProcessId& primary_pid);

    bool launch_traffic_gen_impl(ExecutionMode mode, double ratio_pct, int pause, const std::vector<std::string>& cores, const std::vector<int>& mem_nodes, const std::string& log_file, platform::ProcessId& out_pid, uint64_t array_elements_override = 0);

#if USE_MPI_SPAWN
    bool launch_traffic_gen_mpi(ExecutionMode mode, double ratio_pct, int pause, int cores, const std::vector<int>& mem_nodes, const std::string& log_file, platform::ProcessId& out_pid);
#endif
    bool read_traffic_gen_pid(const std::string& pid_filename, platform::ProcessId& traffic_gen_pid) const;
    bool cleanup_zombie_traffic_gen();
    std::string get_membind_arg(int default_node) const;

    std::string unique_id_;
    std::string ready_fifo_path_;
    int expected_ready_count_;
    std::string last_traffic_gen_log_file_;

    bool prepare_ready_fifo(int expected_workers);
    void generate_unique_names();
    void print_recent_traffic_gen_log_excerpt() const;
    uint64_t active_traffic_gen_array_elements(ExecutionMode mode) const;

    platform::ProcessGroup traffic_gen_group_;

    std::vector<std::string> cached_core_list_;
    int cached_traffic_gen_cores_;
    std::vector<std::string> cached_explicit_cores_;

    bool resolve_flex_core_assignment(int traffic_gen_cores, FlexCoreAssignment& assignment, std::string& error_message);
    bool resolve_core_list(int traffic_gen_cores, const std::vector<std::string>& explicit_cores, std::vector<std::string>& out_cores);
};

#endif
