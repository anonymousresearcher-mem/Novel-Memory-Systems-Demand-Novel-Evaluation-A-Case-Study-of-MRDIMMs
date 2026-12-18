/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "utils/SubprocessCapture.h"

#include "platform/Process.h"

namespace subprocess {

namespace {

platform::RunOptions to_platform(const Options& opts) {
    platform::RunOptions out;
    out.timeout = opts.timeout;
    out.max_output_bytes = opts.max_output_bytes;
    return out;
}

Result from_platform(platform::RunResult&& r) {
    Result out;
    out.output = std::move(r.output);
    out.exit_status = r.exit_status;
    out.timed_out = r.timed_out;
    out.spawn_failed = r.spawn_failed;
    return out;
}

} // namespace

Result capture(const std::string& program,
               const std::vector<std::string>& args,
               const Options& opts) {
    return from_platform(platform::run(program, args, to_platform(opts)));
}

Result capture_shell(const std::string& command, const Options& opts) {
    return from_platform(platform::run_shell(command, to_platform(opts)));
}

std::string run_shell(const std::string& command, const Options& opts) {
    return capture_shell(command, opts).output;
}

std::string run(const std::string& program,
                const std::vector<std::string>& args,
                const Options& opts) {
    return capture(program, args, opts).output;
}

}
