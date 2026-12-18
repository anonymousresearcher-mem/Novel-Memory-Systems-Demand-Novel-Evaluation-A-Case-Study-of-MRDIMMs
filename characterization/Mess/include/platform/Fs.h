/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef PLATFORM_FS_H
#define PLATFORM_FS_H

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace platform {

std::vector<std::string> list_matching(const std::string& pattern);
std::string temp_dir();
std::filesystem::path executable_path();
bool is_executable(const std::filesystem::path& path);
std::optional<std::filesystem::path> which(const std::string& program);
std::string local_path(const std::string& posix_path);
std::string exe_name(const std::string& stem);

}

#endif // PLATFORM_FS_H
