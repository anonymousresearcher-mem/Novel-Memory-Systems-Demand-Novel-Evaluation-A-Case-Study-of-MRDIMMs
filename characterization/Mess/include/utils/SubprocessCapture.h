/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef UTILS_SUBPROCESS_CAPTURE_H
#define UTILS_SUBPROCESS_CAPTURE_H

#include <chrono>
#include <cstddef>
#include <string>
#include <vector>

namespace subprocess {

struct Options {
    std::chrono::milliseconds timeout = std::chrono::seconds(10);
    std::size_t max_output_bytes = 65536;
};

struct Result {
    std::string output;
    int  exit_status  = -1;
    bool timed_out    = false;
    bool spawn_failed = false;
    bool ok() const { return !spawn_failed && !timed_out && exit_status == 0; }
};

Result capture_shell(const std::string& command, const Options& opts = {});

Result capture(const std::string& program, const std::vector<std::string>& args, const Options& opts = {});

std::string run_shell(const std::string& command, const Options& opts = {});

std::string run(const std::string& program, const std::vector<std::string>& args, const Options& opts = {});

}

#endif
