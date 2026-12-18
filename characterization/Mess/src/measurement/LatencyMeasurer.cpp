/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "Measurement.h"
#include "measurement/BurstCompletion.h"
#include <cerrno>
#include <chrono>
#include <cstring>
#include <iostream>
#include <map>
#include <sstream>

LatencyMeasurer::LatencyMeasurer(const BenchmarkConfig& config, PtrChaseProcessManager* ptrchase_manager)
    : config_(config),
      ptrchase_manager_(ptrchase_manager) {
}

bool LatencyMeasurer::start_burst_async() {
    if (burst_running_ || burst_failed()) {
        return false;
    }
    
    if (ptrchase_manager_->pid() <= 0) {
        return fail_burst("pointer-chase process is not running");
    }
    
    if (!ptrchase_manager_->ensure_semaphores()) {
        return fail_burst("cannot open pointer-chase semaphores");
    }

    ptrchase_manager_->drain_done_sem();

    burst_pipe_ = platform::MessagePipe::open_reader(ptrchase_manager_->pipe_path());
    if (!burst_pipe_.valid()) {
        if (config_.verbosity >= 2) {
            std::cerr << "    [BURST] Failed to open pipe async (" << ptrchase_manager_->pipe_path() << "): " << std::strerror(errno) << std::endl;
        }
        return fail_burst("cannot open pointer-chase result pipe");
    }

    if (!ptrchase_manager_->start_sem().post()) {
        return fail_burst("cannot start pointer-chase burst");
    }

    burst_start_time_ = std::chrono::steady_clock::now();
    burst_running_ = true;
    
    return true;
}

bool LatencyMeasurer::try_collect_burst_async(PerfBurstCounters& out) {
    if (!burst_running_) {
        return false;
    }

    std::string line, error;
    const auto state = measurement::poll_burst_completion(
        ptrchase_manager_->done_sem(), burst_pipe_, ptrchase_manager_->pid(),
        burst_start_time_ + std::chrono::seconds(60), line, error);
    if (state == measurement::BurstCompletion::Pending) return false;
    if (state != measurement::BurstCompletion::Complete) return fail_burst(error);

    burst_pipe_.close();
    burst_running_ = false;

    // Require complete numeric fields. A malformed record must not become a
    // zero-valued sample, or repeatedly restart outside the bounded retry loop.
    std::map<std::string, long long> values;
    std::istringstream fields(line);
    std::string field;
    while (fields >> field) {
        const auto equal = field.find('=');
        if (equal == std::string::npos) return fail_burst("malformed pointer-chase result");
        try {
            size_t consumed = 0;
            const std::string number = field.substr(equal + 1);
            const long long value = std::stoll(number, &consumed);
            if (consumed != number.size()) return fail_burst("malformed pointer-chase counter");
            values[field.substr(0, equal)] = value;
        } catch (...) {
            return fail_burst("malformed pointer-chase counter");
        }
    }
    for (const char* key : {"cycles", "instructions", "tlb1", "tlb2",
                            "duration_ns", "accesses", "pointer_chase_thread_ns", "hugepages"}) {
        if (!values.count(key) || values[key] < 0) return fail_burst("missing or invalid pointer-chase counter");
    }
    if (values["duration_ns"] == 0 || values["accesses"] == 0 || values["pointer_chase_thread_ns"] == 0) {
        return fail_burst("missing pointer-chase timing or accesses; regenerate ptr_chase");
    }
    out = PerfBurstCounters{};
    out.cycles = static_cast<double>(values["cycles"]);
    out.instructions = static_cast<double>(values["instructions"]);
    out.tlb1miss = static_cast<double>(values["tlb1"]);
    out.tlb2miss = static_cast<double>(values["tlb2"]);
    out.using_hugepages = values["hugepages"] != 0;
    out.duration_s = static_cast<double>(values["duration_ns"]) / 1e9;
    out.accesses = static_cast<double>(values["accesses"]);
    out.pointer_chase_thread_ns = static_cast<double>(values["pointer_chase_thread_ns"]);
    out.tlb1_event_name = expected_tlb1_event_;
    out.tlb2_event_name = expected_tlb2_event_;
    return true;
}

bool LatencyMeasurer::fail_burst(const std::string& error) {
    reset();
    burst_error_ = error;
    return false;
}

void LatencyMeasurer::reset() {
    burst_pipe_.close();
    burst_running_ = false;
    burst_error_.clear();
}
