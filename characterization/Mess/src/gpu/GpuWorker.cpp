/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "gpu/GpuWorker.h"
#include <algorithm>
#include <utility>

namespace {
constexpr std::chrono::minutes kStartTimeout{5};
constexpr std::chrono::minutes kSampleTimeout{2};

std::chrono::milliseconds sample_timeout(int pause) {
    return kSampleTimeout + std::chrono::milliseconds(static_cast<long long>(pause) / 50);
}
}

GpuWorker::GpuWorker(std::string executable, std::vector<std::string> args, std::string working_dir, const std::string& log_path)
    : executable_(std::move(executable)), args_(std::move(args)), working_dir_(std::move(working_dir)),
      log_(log_path, std::ios::app) {}

bool GpuWorker::sample(const std::string& mode, int ratio_pct, int pause, std::string& line, std::string& error
    , int flex_sms
    ) {
    if (!process_ && !start(error)) return false;
    std::string request = mode + " " + std::to_string(ratio_pct) + " " + std::to_string(pause);
    if (flex_sms >= 0) request += " " + std::to_string(flex_sms);
    log_ << "> " << request << '\n';
    if (!process_->write_line(request)) {
        error = "GPU worker stopped accepting requests";
        stop();
        return false;
    }
    if (receive("SAMPLE", sample_timeout(pause), line, error)) return true;
    stop();
    return false;
}

void GpuWorker::stop() {
    process_.reset();
    log_.flush();
}

bool GpuWorker::start(std::string& error) {
    process_ = platform::Coprocess::spawn(executable_, args_, working_dir_, error);
    if (!process_) return false;
    if (receive("READY", kStartTimeout, ready_, error)) return true;
    stop();
    return false;
}

bool GpuWorker::receive(const std::string& expected, std::chrono::milliseconds timeout, std::string& line, std::string& error) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    for (;;) {
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now());
        switch (process_->read_line(line, std::max(remaining, std::chrono::milliseconds(0)))) {
            case platform::ReceiveStatus::Data:
                log_ << line << '\n';
                if (line.rfind(expected + " ", 0) == 0) return true;
                if (line.rfind("ERROR", 0) == 0) {
                    error = "GPU worker: " + line;
                    return false;
                }
                continue;
            case platform::ReceiveStatus::Timeout:
                error = "GPU worker timed out waiting for " + expected;
                return false;
            case platform::ReceiveStatus::Eof:
                error = "GPU worker exited before " + expected;
                return false;
            default:
                error = "GPU worker output could not be read";
                return false;
        }
    }
}
