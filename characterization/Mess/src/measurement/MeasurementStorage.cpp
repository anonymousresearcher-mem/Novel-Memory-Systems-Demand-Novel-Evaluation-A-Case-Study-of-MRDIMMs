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

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <system_error>
#include "platform/Ipc.h"
#include <unistd.h>   // getpid, for the temporary-file name

#include "Utils.h"

namespace fs = std::filesystem;

MeasurementStorage::MeasurementStorage(const BenchmarkConfig& config, int verbosity, const std::string& output_root_override)
    : config_(config),
      verbosity_(verbosity),
      output_root_override_(output_root_override),
      measurement_root_is_temp_(!config.profile_output),
      directories_created_(false) {
    initialize_storage();
}

MeasurementStorage::~MeasurementStorage() {
    if (measurement_root_is_temp_ && !measurement_root_.empty()) {
        std::error_code ec;
        fs::remove_all(measurement_root_, ec);
        if (ec && verbosity_ >= 2) {
            std::cerr << "Warning: Failed to remove temporary measurement directory '"
                      << measurement_root_ << "': " << ec.message() << std::endl;
        }
    }
}

void MeasurementStorage::ensure_directories_exist() const {
    if (directories_created_) return;

    fs::create_directories(measurement_logs_dir_);
    if (verbosity_ < 3) {
        std::ofstream info(measurement_logs_dir_ + "/info.txt");
        if (info.is_open()) {
            info << "For detailed TrafficGen log files, use verbosity >= 3 (--verbose 3)\n";
        }
    }
    fs::create_directories(measurement_bw_dir_);
    fs::create_directories(measurement_lat_dir_);

    if (config_.instruction_sampling) {
        fs::create_directories(measurement_sampler_dir_);
    }
    if (config_.power_enabled) {
        fs::create_directories(measurement_power_dir_);
    }

    directories_created_ = true;
}

void MeasurementStorage::initialize_storage() {
    auto assign_paths = [this](const std::string& root) {
        measurement_root_ = root;
        measurement_logs_dir_ = measurement_root_ + "/logs";

        measurement_bw_dir_ = measurement_root_ + "/bw";
        measurement_lat_dir_ = measurement_root_ + "/lat";
        measurement_sampler_dir_ = measurement_root_ + "/sampler";
        measurement_power_dir_ = measurement_root_ + "/power";
    };

    if (measurement_root_is_temp_) {
        assign_paths(create_temp_measurement_root());
    } else {
        if (!output_root_override_.empty()) {
            assign_paths(output_root_override_);
        } else {
            assign_paths(config_.output_root + "/multisequential");
        }
    }

    try {
        ensure_directories_exist();

    } catch (const fs::filesystem_error& ex) {
        if (measurement_root_is_temp_) {
            throw std::runtime_error(
                std::string("Failed to create temporary measurement directory at '") +
                measurement_root_ + "': " + ex.what());
        }
        throw;
    }

    if (measurement_root_is_temp_ && verbosity_ >= 2) {
        std::cout << "  Profile output disabled: staging measurement artifacts under "
                  << measurement_root_ << std::endl;
    }
}

std::string MeasurementStorage::create_temp_measurement_root() const {
    fs::path temp_base;
    try {
        temp_base = fs::temp_directory_path();
    } catch (const fs::filesystem_error&) {
        temp_base = "/tmp";
    }

    auto timestamp = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch())
                         .count();
    std::ostringstream oss;
    oss << "mess_measurements_" << getpid() << "_" << timestamp;
    return (temp_base / oss.str()).string();
}

std::string MeasurementStorage::bw_file_path(double ratio_pct, int pause) const {
    return measurement_bw_dir_ + "/bw_" + std::to_string(static_cast<int>(ratio_pct)) +
           "_" + std::to_string(pause) + ".txt";
}

std::string MeasurementStorage::lat_file_path(double ratio_pct, int pause) const {
    return measurement_lat_dir_ + "/lat_" + std::to_string(static_cast<int>(ratio_pct)) +
           "_" + std::to_string(pause) + ".txt";
}

std::string MeasurementStorage::sampler_file_path(double ratio_pct, int pause) const {
    return measurement_sampler_dir_ + "/sampler_" + std::to_string(static_cast<int>(ratio_pct)) +
           "_" + std::to_string(pause) + ".csv";
}

std::string MeasurementStorage::power_file_path(double ratio_pct, int pause) const {
    return measurement_power_dir_ + "/power_" + std::to_string(static_cast<int>(ratio_pct)) +
           "_" + std::to_string(pause) + ".txt";
}

std::string MeasurementStorage::traffic_gen_log_file_path(double ratio_pct, int pause) const {
    if (verbosity_ < 3) return "/dev/null";
    return measurement_logs_dir_ + "/traffic_gen_log_" +
           std::to_string(static_cast<int>(ratio_pct)) + "_" +
           std::to_string(pause) + ".txt";
}

void MeasurementStorage::cleanup_measurement_files(double ratio_pct, int pause) const {
    const std::string bw_path = bw_file_path(ratio_pct, pause);
    const std::string lat_path = lat_file_path(ratio_pct, pause);
    const std::string sampler_path = sampler_file_path(ratio_pct, pause);

    std::remove(bw_path.c_str());
    std::remove(lat_path.c_str());
    if (config_.instruction_sampling) {
        std::remove(sampler_path.c_str());
    }
    if (config_.power_enabled) {
        std::remove(power_file_path(ratio_pct, pause).c_str());
    }

    if (verbosity_ >= 3) {
        std::remove(traffic_gen_log_file_path(ratio_pct, pause).c_str());
    }
}

bool MeasurementStorage::append_to_file_with_lock(const std::string& filepath, const std::string& content) const {
    platform::FileLock lock = platform::FileLock::acquire(filepath);
    if (!lock.valid()) {
        std::cerr << "Error acquiring lock for file: " << filepath << std::endl;
        return false;
    }

    if (!lock.append(content)) {
        std::cerr << "Error writing to file: " << filepath << std::endl;
        return false;
    }

    return true;
}

bool MeasurementStorage::append_sampler_samples(double ratio_pct, int pause,
                                             const std::vector<uint64_t>& latencies_cycles) const {
    if (latencies_cycles.empty()) return true;

    std::string filepath = sampler_file_path(ratio_pct, pause);

    // Read existing samples from file (if any)
    std::vector<uint64_t> all_samples;
    if (fs::exists(filepath) && fs::file_size(filepath) > 0) {
        std::ifstream in(filepath);
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line == "latency_cycles") continue;
            try { all_samples.push_back(std::stoull(line)); }
            catch (...) {}
        }
    }

    // Merge new samples and sort
    all_samples.insert(all_samples.end(), latencies_cycles.begin(), latencies_cycles.end());
    std::sort(all_samples.begin(), all_samples.end());

    // Overwrite file with sorted data
    std::ostringstream oss;
    oss << "latency_cycles\n";
    for (uint64_t cyc : all_samples) {
        oss << cyc << "\n";
    }

    std::ofstream out(filepath, std::ios::trunc);
    if (!out.is_open()) return false;
    out << oss.str();
    return out.good();
}

void MeasurementStorage::write_plotter_file(const CPUCapabilities& caps, const std::string& binding_type, double tlb_ns, int cache_line_size, int worker_cores,
    int multisequential_cores, int random_cores,
    double upi_scaling_factor, double page_walk_lat_ns, const GPUCapabilities* gpu_caps) const {
    if (measurement_root_is_temp_) {
        return;
    }

    std::filesystem::path plotter_path = std::filesystem::path(measurement_root_) / "plotter.txt";
    if (config_.run_gpu) append_gpu_workload_config_to_plotter(plotter_path, config_);
    const int plotter_bytes_per_cas = bytes_per_cas_ > 0 ? bytes_per_cas_ : cache_line_size;
    append_memory_config_to_plotter(plotter_path, caps, binding_type, tlb_ns, plotter_bytes_per_cas, worker_cores,
                                    multisequential_cores, random_cores,
                                    upi_scaling_factor, page_walk_lat_ns, gpu_caps);
}
