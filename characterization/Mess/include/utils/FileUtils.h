/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef UTILS_FILE_UTILS_H
#define UTILS_FILE_UTILS_H

#include <cctype>
#include <cstdlib>
#include <functional>
#include <filesystem>
#include <fstream>
#include <string>

#include <dirent.h>
#include <unistd.h>

namespace file_utils {

inline bool read_first_line(const std::filesystem::path& path, std::string& out) {
    std::ifstream f(path);
    if (!f.is_open()) return false;
    if (!std::getline(f, out)) return false;
    while (!out.empty() && std::isspace(static_cast<unsigned char>(out.back())))
        out.pop_back();
    return true;
}

inline bool read_double_file(const std::filesystem::path& path, double& value) {
    std::string line;
    if (!read_first_line(path, line)) return false;
    char* end = nullptr;
    const double v = std::strtod(line.c_str(), &end);
    if (end == line.c_str()) return false;
    value = v;
    return true;
}

inline std::string read_token(const std::string& path) {
    std::ifstream f(path);
    if (!f) return "";
    std::string val;
    f >> val;
    return val;
}

inline bool read_int_file(const std::filesystem::path& path, int& value) {
    std::ifstream file(path);
    if (!file.is_open()) {
        return false;
    }
    return static_cast<bool>(file >> value);
}

inline bool read_long_long_file(const std::filesystem::path& path, long long& value) {
    std::ifstream file(path);
    if (!file.is_open()) {
        return false;
    }
    return static_cast<bool>(file >> value);
}

inline std::string choose_temp_dir() {
    const char* candidates[] = {"/dev/shm", "/tmp"};
    for (const char* d : candidates) {
        if (std::filesystem::exists(d) && access(d, W_OK) == 0) return d;
    }
    return "/tmp";
}

inline bool for_each_dir_entry(const std::string& dir_path,
                               const std::function<void(const std::string&)>& visit) {
    DIR* dir = opendir(dir_path.c_str());
    if (!dir) return false;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        const char* name = entry->d_name;
        if (name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'))) {
            continue;
        }
        visit(name);
    }

    closedir(dir);
    return true;
}

}

#endif
