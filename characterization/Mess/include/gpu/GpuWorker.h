/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef GPU_WORKER_H
#define GPU_WORKER_H

#include "platform/Process.h"
#include <chrono>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

class GpuWorker {
public:
    GpuWorker(std::string executable, std::vector<std::string> args, std::string working_dir, const std::string& log_path);

    bool start(std::string& error);
    bool sample(const std::string& mode, int ratio_pct, int pause, std::string& line, std::string& error
    , int flex_sms = -1
    );
    void stop();
    const std::string& ready() const { return ready_; }

private:
    bool receive(const std::string& expected, std::chrono::milliseconds timeout, std::string& line, std::string& error);

    std::string executable_;
    std::vector<std::string> args_;
    std::string working_dir_;
    std::ofstream log_;
    std::string ready_;
    std::optional<platform::Coprocess> process_;
};

#endif
