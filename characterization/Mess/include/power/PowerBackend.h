/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef POWER_BACKEND_H
#define POWER_BACKEND_H

#include "power/PowerTypes.h"
#include "platform/Process.h"
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <sys/types.h>
#include <vector>

/**
 * @file PowerBackend.h
 * @brief Backend interfaces and implementations for reading power sources.
 */

/**
 * @brief Base interface for one Linux power-reading backend.
 */
class PowerBackend {
public:
    virtual ~PowerBackend() = default;
    virtual PowerBackendType type() const = 0;
    virtual std::vector<PowerChannelInfo> discover(const std::vector<int>& sockets) = 0;
    virtual bool read_energy_snapshot(std::map<std::string, double>& snapshot) = 0;
    virtual bool read_power_snapshot(std::map<std::string, double>& snapshot) {
        (void)snapshot;
        return false;
    }
    virtual void set_target_pids(const std::vector<platform::ProcessId>& pids) {
        (void)pids;
    }
};

/** @brief Reads Intel RAPL-style powercap domains. */
class PowercapBackend : public PowerBackend {
public:
    PowerBackendType type() const override { return PowerBackendType::POWERCAP; }
    std::vector<PowerChannelInfo> discover(const std::vector<int>& sockets) override;
    bool read_energy_snapshot(std::map<std::string, double>& snapshot) override;

private:
    std::vector<PowerChannelInfo> channels_;
};

/** @brief Reads power values from hwmon sensors. */
class HwmonBackend : public PowerBackend {
public:
    PowerBackendType type() const override { return PowerBackendType::HWMON; }
    std::vector<PowerChannelInfo> discover(const std::vector<int>& sockets) override;
    bool read_energy_snapshot(std::map<std::string, double>& snapshot) override;
    bool read_power_snapshot(std::map<std::string, double>& snapshot) override;

private:
    std::vector<PowerChannelInfo> channels_;
};

/** @brief Reads power values through lm-sensors. */
class LmSensorsBackend : public PowerBackend {
public:
    PowerBackendType type() const override { return PowerBackendType::LM_SENSORS; }
    std::vector<PowerChannelInfo> discover(const std::vector<int>& sockets) override;
    bool read_energy_snapshot(std::map<std::string, double>& snapshot) override;
    bool read_power_snapshot(std::map<std::string, double>& snapshot) override;

private:
    std::vector<PowerChannelInfo> channels_;
};

/** @brief Reads power sensors through IPMI. */
class IpmiBackend : public PowerBackend {
public:
    PowerBackendType type() const override { return PowerBackendType::IPMI; }
    std::vector<PowerChannelInfo> discover(const std::vector<int>& sockets) override;
    bool read_energy_snapshot(std::map<std::string, double>& snapshot) override;
    bool read_power_snapshot(std::map<std::string, double>& snapshot) override;
    void set_sensor_names(const std::vector<std::string>& names);
    void add_sensor_names(const std::vector<std::string>& names);
    void take_snapshot();

private:
    static constexpr const char* SDR_CACHE_PATH = "/tmp/mess_sdr.cache";
    static constexpr double TIMING_DEVIATION_FACTOR = 3.0;

    std::vector<std::string> sensor_names_;
    std::map<std::string, double> last_snapshot_;
    bool has_snapshot_ = false;
    double total_snapshot_time_ = 0.0;
    int snapshot_count_ = 0;

    bool ensure_cache();
    bool rebuild_cache();
    bool run_snapshot();
};

/** @brief Reads energy events through Linux `perf`. */
class PerfPowerBackend : public PowerBackend {
public:
    ~PerfPowerBackend() override;
    PowerBackendType type() const override { return PowerBackendType::PERF; }
    std::vector<PowerChannelInfo> discover(const std::vector<int>& sockets) override;
    bool read_energy_snapshot(std::map<std::string, double>& snapshot) override;

    bool start_measurement();
    bool stop_measurement();
    const std::map<std::string, double>& get_results() const { return results_; }
    double measured_seconds() const { return measured_seconds_; }
    const std::vector<PowerChannelInfo>& get_channels() const { return channels_; }
    void set_channels(const std::vector<PowerChannelInfo>& channels);
    void set_target_pids(const std::vector<platform::ProcessId>& pids) override;
    bool is_measuring() const { return measurement_running_; }
    void set_verbosity(int v) { verbosity_ = v; }

private:
    /** @brief Raw A64FX energy event descriptor. */
    struct A64FXEventSpec {
        const char* key;
        uint64_t config;
    };

    /** @brief Open perf file descriptor for one A64FX energy event. */
    struct A64FXCounterFD {
        pid_t pid = 0;
        std::string key;
        int fd = -1;
        uint64_t start_value = 0;
    };

    std::vector<PowerChannelInfo> channels_;
    std::vector<platform::ProcessId> target_pids_;
    std::vector<A64FXCounterFD> a64fx_counter_fds_;
    pid_t perf_pid_ = -1;
    std::string tmp_file_;
    std::map<std::string, double> results_;
    double measured_seconds_ = 0.0;
    bool measurement_running_ = false;
    bool use_a64fx_raw_energy_ = false;
    int call_count_ = 0;
    int verbosity_ = 0;

    static bool test_perf_event(const std::string& event);
    static bool is_a64fx_system();
    static bool test_a64fx_raw_event(uint64_t config);
    std::string build_event_string() const;
    bool parse_output_file();
    bool start_measurement_a64fx_raw();
    bool stop_measurement_a64fx_raw();
};

#endif
