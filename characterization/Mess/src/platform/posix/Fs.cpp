/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "platform/Fs.h"

#include <glob.h>
#include <unistd.h>

#include <cstdlib>
#include <sstream>

#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

namespace platform {

std::vector<std::string> list_matching(const std::string& pattern) {
    std::vector<std::string> out;

    glob_t matches{};
    if (glob(pattern.c_str(), 0, nullptr, &matches) != 0) {
        globfree(&matches);
        return out;
    }

    out.reserve(matches.gl_pathc);
    for (size_t i = 0; i < matches.gl_pathc; ++i) {
        out.emplace_back(matches.gl_pathv[i]);
    }
    globfree(&matches);
    return out;
}

std::string temp_dir() {
    return "/tmp";
}

std::filesystem::path executable_path() {
#ifdef __APPLE__
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string buf(size, '\0');
    if (_NSGetExecutablePath(buf.data(), &size) != 0) {
        return {};
    }
    std::error_code ec;
    std::filesystem::path resolved = std::filesystem::canonical(buf.c_str(), ec);
    return ec ? std::filesystem::path(buf.c_str()) : resolved;
#else
    std::error_code ec;
    std::filesystem::path exe_path = std::filesystem::canonical("/proc/self/exe", ec);
    return ec ? std::filesystem::path{} : exe_path;
#endif
}

bool is_executable(const std::filesystem::path& path) {
    return access(path.c_str(), X_OK) == 0;
}

std::optional<std::filesystem::path> which(const std::string& program) {
    if (program.empty()) {
        return std::nullopt;
    }

    const char* path_env = std::getenv("PATH");
    if (!path_env) {
        return std::nullopt;
    }

    std::stringstream path_stream(path_env);
    std::string path_entry;
    while (std::getline(path_stream, path_entry, ':')) {
        if (path_entry.empty()) {
            path_entry = ".";
        }
        std::filesystem::path candidate = std::filesystem::path(path_entry) / program;
        if (is_executable(candidate)) {
            return candidate;
        }
    }

    return std::nullopt;
}

std::string local_path(const std::string& posix_path) {
    return posix_path;
}

std::string exe_name(const std::string& stem) {
    return stem;
}

}
