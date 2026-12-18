/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "power/PowerMeasurer.h"
#include "platform/Console.h"   // platform::glyph
#include "utils/StringUtils.h"
#include <iostream>
#include <iomanip>
#include <set>

namespace {

bool is_sysio_label_pm(const std::string& label) {
    if (string_utils::contains_ci(label, "sysio")) return true;
    return string_utils::contains_word(label, "soc");
}

bool is_cpu_label_pm(const std::string& label) {
    return string_utils::contains_ci(label, "cpu") || string_utils::contains_ci(label, "vdd_cpu") || string_utils::contains_ci(label, "core");
}

bool is_total_label_pm(const std::string& label) {
    if (is_cpu_label_pm(label) || is_sysio_label_pm(label)) return false;
    if (string_utils::contains_ci(label, "grace power")) return true;
    if (string_utils::contains_ci(label, "socket") && string_utils::contains_ci(label, "power")) return true;
    if (string_utils::contains_ci(label, "total") && string_utils::contains_ci(label, "power")) return true;
    if (string_utils::contains_ci(label, "platform") && string_utils::contains_ci(label, "power")) return true;
    if (string_utils::contains_ci(label, "system") && string_utils::contains_ci(label, "power")) return true;
    return false;
}

}

PowerMeasurer::PowerMeasurer(const PowerElection& election, int verbosity)
    : election_(election), verbosity_(verbosity) {

    auto init_backend = [this](PowerBackend* be, const PowerElection::MetricSource& src) {
        if (!be) return;
        if (be->type() == PowerBackendType::IPMI) {
            std::vector<std::string> names;
            for (const auto& ch : src.channels) {
                if (!ch.is_energy_counter) names.push_back(ch.name);
            }
            static_cast<IpmiBackend*>(be)->set_sensor_names(names);
        } else if (be->type() == PowerBackendType::PERF) {
            auto* perf = static_cast<PerfPowerBackend*>(be);
            perf->set_channels(src.channels);
            perf->set_verbosity(verbosity_);
        } else {
            be->discover(election_.sockets.empty() ? std::vector<int>{0} : election_.sockets);
        }
    };

    auto add_ipmi_names = [](PowerBackend* be, const PowerElection::MetricSource& src) {
        if (!be || be->type() != PowerBackendType::IPMI) return;
        auto* ipmi = static_cast<IpmiBackend*>(be);
        std::vector<std::string> names;
        for (const auto& ch : src.channels) {
            if (!ch.is_energy_counter) names.push_back(ch.name);
        }
        ipmi->add_sensor_names(names);
    };

    if (election_.cpu.available) {
        cpu_backend_ = create_backend(election_.cpu.backend);
        init_backend(cpu_backend_.get(), election_.cpu);
    }
    if (election_.memory.available) {
        if (election_.memory.backend == election_.cpu.backend && cpu_backend_) {
            memory_backend_ = nullptr;
            add_ipmi_names(cpu_backend_.get(), election_.memory);
            if (election_.memory.backend == PowerBackendType::PERF) {
                auto* perf = static_cast<PerfPowerBackend*>(cpu_backend_.get());
                auto existing = perf->get_channels();
                for (const auto& ch : election_.memory.channels) {
                    existing.push_back(ch);
                }
                perf->set_channels(existing);
            }
        } else {
            memory_backend_ = create_backend(election_.memory.backend);
            init_backend(memory_backend_.get(), election_.memory);
        }
    }
    if (election_.system.available) {
        bool shared_with_cpu = (election_.system.backend == election_.cpu.backend && cpu_backend_);
        bool shared_with_mem = (election_.system.backend == election_.memory.backend && memory_backend_);
        if (!shared_with_cpu && !shared_with_mem) {
            system_backend_ = create_backend(election_.system.backend);
            init_backend(system_backend_.get(), election_.system);
        } else if (shared_with_cpu) {
            add_ipmi_names(cpu_backend_.get(), election_.system);
            if (election_.system.backend == PowerBackendType::PERF) {
                auto* perf = static_cast<PerfPowerBackend*>(cpu_backend_.get());
                auto existing = perf->get_channels();
                for (const auto& ch : election_.system.channels) {
                    existing.push_back(ch);
                }
                perf->set_channels(existing);
            }
        } else if (shared_with_mem) {
            add_ipmi_names(memory_backend_.get(), election_.system);
            if (election_.system.backend == PowerBackendType::PERF) {
                auto* perf = static_cast<PerfPowerBackend*>(memory_backend_.get());
                auto existing = perf->get_channels();
                for (const auto& ch : election_.system.channels) {
                    existing.push_back(ch);
                }
                perf->set_channels(existing);
            }
        }
    }
}

void PowerMeasurer::set_target_pids(const std::vector<platform::ProcessId>& pids) {
    auto assign = [&](PowerBackend* backend) {
        if (!backend) {
            return;
        }
        backend->set_target_pids(pids);
    };

    assign(cpu_backend_.get());
    assign(memory_backend_.get());
    assign(system_backend_.get());
}

std::unique_ptr<PowerBackend> PowerMeasurer::create_backend(PowerBackendType type) {
    switch (type) {
        case PowerBackendType::POWERCAP: return std::make_unique<PowercapBackend>();
        case PowerBackendType::HWMON:    return std::make_unique<HwmonBackend>();
        case PowerBackendType::LM_SENSORS: return std::make_unique<LmSensorsBackend>();
        case PowerBackendType::IPMI:     return std::make_unique<IpmiBackend>();
        case PowerBackendType::PERF:     return std::make_unique<PerfPowerBackend>();
        case PowerBackendType::NONE:     return nullptr;
    }
    return nullptr;
}

void PowerMeasurer::record_lm_sensors_samples() {
    PowerBackend* backends[] = {cpu_backend_.get(), memory_backend_.get(), system_backend_.get()};

    for (size_t i = 0; i < 3; ++i) {
        PowerBackend* backend = backends[i];
        if (!backend || backend->type() != PowerBackendType::LM_SENSORS) continue;

        bool seen = false;
        for (size_t j = 0; j < i; ++j) {
            if (backends[j] == backend) {
                seen = true;
                break;
            }
        }
        if (seen) continue;

        std::map<std::string, double> snap;
        if (!backend->read_power_snapshot(snap)) continue;

        const double seconds = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - start_time_).count();
        std::lock_guard<std::mutex> lock(lm_sensors_sampler_mutex_);
        for (const auto& [path, watts] : snap) {
            lm_sensors_power_samples_[path].add(watts, seconds);
        }
    }
}

void PowerMeasurer::maybe_start_lm_sensors_sampler() {
    lm_sensors_power_samples_.clear();
    lm_sensors_sampling_enabled_ = false;

    PowerBackend* backends[] = {cpu_backend_.get(), memory_backend_.get(), system_backend_.get()};
    for (PowerBackend* backend : backends) {
        if (backend && backend->type() == PowerBackendType::LM_SENSORS) {
            lm_sensors_sampling_enabled_ = true;
            break;
        }
    }

    if (!lm_sensors_sampling_enabled_) return;

    lm_sensors_sampler_stop_.store(false);
    record_lm_sensors_samples();
    lm_sensors_sampler_thread_ = std::thread([this]() {
        std::unique_lock<std::mutex> lock(lm_sensors_sampler_wait_mutex_);
        while (!lm_sensors_sampler_wakeup_.wait_for(lock, std::chrono::seconds(1),
                    [this]() { return lm_sensors_sampler_stop_.load(); })) {
            lock.unlock();
            record_lm_sensors_samples();
            lock.lock();
        }
    });
}

void PowerMeasurer::stop_lm_sensors_sampler() {
    if (!lm_sensors_sampling_enabled_) return;

    {
        std::lock_guard<std::mutex> lock(lm_sensors_sampler_wait_mutex_);
        lm_sensors_sampler_stop_.store(true);
    }
    lm_sensors_sampler_wakeup_.notify_one();
    if (lm_sensors_sampler_thread_.joinable()) {
        lm_sensors_sampler_thread_.join();
    }
    record_lm_sensors_samples();
    lm_sensors_sampling_enabled_ = false;
}

void PowerMeasurer::record_hwmon_samples() {
    PowerBackend* backends[] = {cpu_backend_.get(), memory_backend_.get(), system_backend_.get()};

    for (size_t i = 0; i < 3; ++i) {
        PowerBackend* backend = backends[i];
        if (!backend || backend->type() != PowerBackendType::HWMON) continue;

        bool seen = false;
        for (size_t j = 0; j < i; ++j) {
            if (backends[j] == backend) {
                seen = true;
                break;
            }
        }
        if (seen) continue;

        std::map<std::string, double> snap;
        if (!backend->read_power_snapshot(snap)) continue;

        const double seconds = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - start_time_).count();
        std::lock_guard<std::mutex> lock(hwmon_sampler_mutex_);
        for (const auto& [path, watts] : snap) {
            hwmon_power_samples_[path].add(watts, seconds);
        }
    }
}

void PowerMeasurer::maybe_start_hwmon_sampler() {
    hwmon_power_samples_.clear();
    hwmon_sampling_enabled_ = false;

    PowerBackend* backends[] = {cpu_backend_.get(), memory_backend_.get(), system_backend_.get()};
    for (PowerBackend* backend : backends) {
        if (backend && backend->type() == PowerBackendType::HWMON) {
            hwmon_sampling_enabled_ = true;
            break;
        }
    }

    if (!hwmon_sampling_enabled_) return;

    hwmon_sampler_stop_.store(false);
    record_hwmon_samples();
    hwmon_sampler_thread_ = std::thread([this]() {
        std::unique_lock<std::mutex> lock(hwmon_sampler_wait_mutex_);
        while (!hwmon_sampler_wakeup_.wait_for(lock, std::chrono::milliseconds(50),
                    [this]() { return hwmon_sampler_stop_.load(); })) {
            lock.unlock();
            record_hwmon_samples();
            lock.lock();
        }
    });
}

void PowerMeasurer::stop_hwmon_sampler() {
    if (!hwmon_sampling_enabled_) return;

    {
        std::lock_guard<std::mutex> lock(hwmon_sampler_wait_mutex_);
        hwmon_sampler_stop_.store(true);
    }
    hwmon_sampler_wakeup_.notify_one();
    if (hwmon_sampler_thread_.joinable()) {
        hwmon_sampler_thread_.join();
    }
    record_hwmon_samples();
    hwmon_sampling_enabled_ = false;
}

bool PowerMeasurer::start() {
    if (running_) return false;
    if (!election_.any_available()) return false;

    energy_before_.clear();
    hwmon_before_.clear();
    start_time_ = std::chrono::steady_clock::now();

    auto start_perf_backend = [](PowerBackend* backend) {
        if (backend && backend->type() == PowerBackendType::PERF) {
            static_cast<PerfPowerBackend*>(backend)->start_measurement();
        }
    };

    start_perf_backend(cpu_backend_.get());
    start_perf_backend(memory_backend_.get());
    start_perf_backend(system_backend_.get());

    auto read_energy = [&](PowerBackend* backend) {
        if (backend && backend->type() != PowerBackendType::PERF) {
            std::map<std::string, double> snap;
            if (backend->read_energy_snapshot(snap)) {
                energy_before_.insert(snap.begin(), snap.end());
            }
        }
    };

    read_energy(cpu_backend_.get());
    read_energy(memory_backend_.get());
    read_energy(system_backend_.get());

    auto read_sampled_power = [&](PowerBackend* backend) {
        if (backend &&
            (backend->type() == PowerBackendType::HWMON ||
             backend->type() == PowerBackendType::LM_SENSORS)) {
            std::map<std::string, double> snap;
            if (backend->read_power_snapshot(snap)) {
                hwmon_before_.insert(snap.begin(), snap.end());
            }
        }
    };

    read_sampled_power(cpu_backend_.get());
    read_sampled_power(memory_backend_.get());
    read_sampled_power(system_backend_.get());
    maybe_start_lm_sensors_sampler();
    maybe_start_hwmon_sampler();

    running_ = true;
    return true;
}

void PowerMeasurer::take_ipmi_snapshot() {
    auto snap = [](PowerBackend* be) {
        if (be && be->type() == PowerBackendType::IPMI)
            static_cast<IpmiBackend*>(be)->take_snapshot();
    };
    snap(cpu_backend_.get());
    snap(memory_backend_.get());
    snap(system_backend_.get());
}

PowerSample PowerMeasurer::stop() {
    PowerSample sample;
    if (!running_) return sample;

    stop_lm_sensors_sampler();
    stop_hwmon_sampler();
    auto end_time = std::chrono::steady_clock::now();
    std::chrono::duration<double> dur = end_time - start_time_;
    sample.duration_s = dur.count();
    running_ = false;

    if (sample.duration_s <= 0.0) return sample;

    auto compute_powercap_metric = [&](const PowerElection::MetricSource& src,
                                       PowerBackend* backend,
                                       double& watts, double& joules, bool& has) {
        if (!src.available || src.backend != PowerBackendType::POWERCAP || !backend) return;

        std::map<std::string, double> after;
        if (!backend->read_energy_snapshot(after)) return;

        double total_j = 0.0;
        bool any = false;
        for (const auto& ch : src.channels) {
            auto it_before = energy_before_.find(ch.path);
            auto it_after = after.find(ch.path);
            if (it_before == energy_before_.end() || it_after == after.end()) continue;

            double delta_uj;
            if (it_after->second >= it_before->second) {
                delta_uj = it_after->second - it_before->second;
            } else if (ch.max_range_uj > 0.0) {
                delta_uj = (ch.max_range_uj - it_before->second) + it_after->second;
            } else {
                continue;
            }

            total_j += delta_uj / 1e6;
            any = true;
        }

        if (any) {
            joules = total_j;
            watts = total_j / sample.duration_s;
            has = true;
        }
    };

    auto compute_hwmon_metric = [&](const PowerElection::MetricSource& src,
                                     PowerBackend* backend,
                                     double& watts, double& joules, bool& has) {
        if (!src.available || src.backend != PowerBackendType::HWMON || !backend) return;

        bool uses_energy = false;
        for (const auto& ch : src.channels) {
            if (ch.is_energy_counter) {
                uses_energy = true;
                break;
            }
        }

        if (uses_energy) {
            std::map<std::string, double> after;
            if (!backend->read_energy_snapshot(after)) return;

            double total_j = 0.0;
            bool any = false;
            for (const auto& ch : src.channels) {
                if (!ch.is_energy_counter) continue;
                auto it_before = energy_before_.find(ch.path);
                auto it_after = after.find(ch.path);
                if (it_before == energy_before_.end() || it_after == after.end()) continue;

                double delta_j;
                if (it_after->second >= it_before->second) {
                    delta_j = it_after->second - it_before->second;
                } else if (ch.max_range_uj > 0.0) {
                    delta_j = ((ch.max_range_uj / 1e6) - it_before->second) + it_after->second;
                } else {
                    continue;
                }

                total_j += delta_j;
                any = true;
            }

            if (any) {
                joules = total_j;
                watts = total_j / sample.duration_s;
                has = true;
            }
            return;
        }

        if (!hwmon_power_samples_.empty()) {
            std::lock_guard<std::mutex> lock(hwmon_sampler_mutex_);
            double avg_total_w = 0.0;
            bool any_avg = false;
            for (const auto& ch : src.channels) {
                auto it = hwmon_power_samples_.find(ch.path);
                if (it == hwmon_power_samples_.end() || !it->second.sampled) continue;
                avg_total_w += it->second.average(sample.duration_s);
                any_avg = true;
            }
            if (any_avg) {
                watts = avg_total_w;
                joules = avg_total_w * sample.duration_s;
                has = true;
                return;
            }
        }

        std::map<std::string, double> snap;
        if (!backend->read_power_snapshot(snap)) return;

        double total_w = 0.0;
        bool any = false;
        for (const auto& ch : src.channels) {
            auto it = snap.find(ch.path);
            if (it != snap.end()) {
                double w = it->second;
                auto before_it = hwmon_before_.find(ch.path);
                if (before_it != hwmon_before_.end()) {
                    w = 0.5 * (before_it->second + it->second);
                }
                total_w += w;
                any = true;
            }
        }

        if (any) {
            watts = total_w;
            joules = total_w * sample.duration_s;
            has = true;
        }
    };

    auto compute_sampled_power_metric = [&](const PowerElection::MetricSource& src,
                                            PowerBackendType expected_backend,
                                            PowerBackend* backend,
                                            double& watts, double& joules, bool& has) {
        if (!src.available || src.backend != expected_backend || !backend) return;

        if (expected_backend == PowerBackendType::LM_SENSORS) {
            std::lock_guard<std::mutex> lock(lm_sensors_sampler_mutex_);
            double avg_total_w = 0.0;
            bool any_avg = false;
            for (const auto& ch : src.channels) {
                auto it = lm_sensors_power_samples_.find(ch.path);
                if (it == lm_sensors_power_samples_.end() || !it->second.sampled) continue;
                avg_total_w += it->second.average(sample.duration_s);
                any_avg = true;
            }
            if (any_avg) {
                watts = avg_total_w;
                joules = avg_total_w * sample.duration_s;
                has = true;
                return;
            }
        }

        std::map<std::string, double> snap;
        if (!backend->read_power_snapshot(snap)) return;

        double total_w = 0.0;
        bool any = false;
        for (const auto& ch : src.channels) {
            auto it = snap.find(ch.path);
            if (it == snap.end()) continue;

            double w = it->second;
            auto before_it = hwmon_before_.find(ch.path);
            if (before_it != hwmon_before_.end()) {
                w = 0.5 * (before_it->second + it->second);
            }
            total_w += w;
            any = true;
        }

        if (any) {
            watts = total_w;
            joules = total_w * sample.duration_s;
            has = true;
        }
    };

    auto compute_hwmon_derived_memory = [&](const PowerElection::MetricSource& src,
                                            PowerBackend* backend,
                                            double& watts, double& joules, bool& has) {
        if (!src.available || src.backend != PowerBackendType::HWMON || !backend) return;
        if (src.derived_mode != PowerDerivedMode::HWMON_TOTAL_MINUS_CPU_SYSIO) return;

        bool uses_energy = false;
        for (const auto& ch : src.channels) {
            if (ch.is_energy_counter) {
                uses_energy = true;
                break;
            }
        }

        if (uses_energy) {
            std::map<std::string, double> after;
            if (!backend->read_energy_snapshot(after)) return;

            double total_j = 0.0;
            double cpu_j = 0.0;
            double sysio_j = 0.0;
            bool has_total = false;
            bool has_cpu = false;
            bool has_sysio = false;

            for (const auto& ch : src.channels) {
                if (!ch.is_energy_counter) continue;
                auto it_before = energy_before_.find(ch.path);
                auto it_after = after.find(ch.path);
                if (it_before == energy_before_.end() || it_after == after.end()) continue;

                double delta_j;
                if (it_after->second >= it_before->second) {
                    delta_j = it_after->second - it_before->second;
                } else if (ch.max_range_uj > 0.0) {
                    delta_j = ((ch.max_range_uj / 1e6) - it_before->second) + it_after->second;
                } else {
                    continue;
                }

                if (is_sysio_label_pm(ch.name)) {
                    sysio_j += delta_j;
                    has_sysio = true;
                } else if (is_total_label_pm(ch.name) || ch.metric_class == PowerMetricClass::SYSTEM) {
                    total_j += delta_j;
                    has_total = true;
                } else if (is_cpu_label_pm(ch.name) || ch.metric_class == PowerMetricClass::CPU) {
                    cpu_j += delta_j;
                    has_cpu = true;
                }
            }

            if (!has_total || !has_cpu) return;

            double mem_j = total_j - cpu_j;
            if (has_sysio) {
                double mem_with_sysio_removed = total_j - cpu_j - sysio_j;
                if (mem_with_sysio_removed >= 0.0) {
                    mem_j = mem_with_sysio_removed;
                }
            }
            if (mem_j < 0.0) mem_j = 0.0;
            joules = mem_j;
            watts = mem_j / sample.duration_s;
            has = true;
            return;
        }

        std::map<std::string, double> effective_snap;
        if (!hwmon_power_samples_.empty()) {
            std::lock_guard<std::mutex> lock(hwmon_sampler_mutex_);
            for (const auto& [path, integral] : hwmon_power_samples_) {
                if (integral.sampled) effective_snap[path] = integral.average(sample.duration_s);
            }
        }
        if (effective_snap.empty()) {
            if (!backend->read_power_snapshot(effective_snap)) return;
        }

        double total_w = 0.0;
        double cpu_w = 0.0;
        double sysio_w = 0.0;
        bool has_total = false;
        bool has_cpu = false;
        bool has_sysio = false;

        for (const auto& ch : src.channels) {
            auto it = effective_snap.find(ch.path);
            if (it == effective_snap.end()) continue;

            if (is_sysio_label_pm(ch.name)) {
                sysio_w += it->second;
                has_sysio = true;
            } else if (is_total_label_pm(ch.name)) {
                total_w += it->second;
                has_total = true;
            } else if (is_cpu_label_pm(ch.name) || ch.metric_class == PowerMetricClass::CPU) {
                cpu_w += it->second;
                has_cpu = true;
            } else if (ch.metric_class == PowerMetricClass::SYSTEM) {
                total_w += it->second;
                has_total = true;
            }
        }

        if (!has_total || !has_cpu) return;

        double mem_w = total_w - cpu_w;
        if (has_sysio) {
            double mem_with_sysio_removed = total_w - cpu_w - sysio_w;
            if (mem_with_sysio_removed >= 0.0) {
                mem_w = mem_with_sysio_removed;
            }
        }
        if (mem_w < 0.0) mem_w = 0.0;
        watts = mem_w;
        joules = mem_w * sample.duration_s;
        has = true;
    };

    auto compute_perf_metric = [&](const PowerElection::MetricSource& src,
                                    PowerBackend* backend,
                                    double& watts, double& joules, bool& has) {
        if (!src.available || src.backend != PowerBackendType::PERF || !backend) return;

        auto* perf_be = static_cast<PerfPowerBackend*>(backend);
        if (perf_be->is_measuring()) {
            perf_be->stop_measurement();
        }
        const auto& results = perf_be->get_results();

        double total_j = 0.0;
        bool any = false;
        std::set<std::string> counted;
        for (const auto& ch : src.channels) {
            if (!counted.insert(ch.path).second) continue;
            auto it = results.find(ch.path);
            if (it != results.end() && it->second > 0.0) {
                total_j += it->second;
                any = true;
            }
        }

        if (any) {
            const double window = perf_be->measured_seconds() > 0.0 ? perf_be->measured_seconds() : sample.duration_s;
            watts = total_j / window;
            joules = watts * sample.duration_s;
            has = true;
        }
    };

    auto compute_ipmi_metric = [&](const PowerElection::MetricSource& src,
                                    PowerBackend* backend,
                                    double& watts, double& joules, bool& has) {
        if (!src.available || src.backend != PowerBackendType::IPMI || !backend) return;

        std::map<std::string, double> power_snap;
        backend->read_power_snapshot(power_snap);

        double total_w = 0.0;
        bool has_power = false;
        for (const auto& ch : src.channels) {
            if (ch.is_energy_counter) continue;
            auto it = power_snap.find(ch.path);
            if (it != power_snap.end()) {
                total_w += it->second;
                has_power = true;
            }
        }

        std::map<std::string, double> energy_snap;
        bool has_energy_snap = backend->read_energy_snapshot(energy_snap);

        double total_j = 0.0;
        bool has_energy = false;
        if (has_energy_snap) {
            for (const auto& ch : src.channels) {
                if (!ch.is_energy_counter) continue;
                auto it_before = energy_before_.find(ch.path);
                auto it_after = energy_snap.find(ch.path);
                if (it_before != energy_before_.end() && it_after != energy_snap.end()) {
                    double delta = it_after->second - it_before->second;
                    if (delta >= 0) {
                        total_j += delta;
                        has_energy = true;
                    }
                }
            }
        }

        if (has_power || has_energy) {
            if (has_power) watts = total_w;
            if (has_energy) joules = total_j;
            else if (has_power) joules = total_w * sample.duration_s;
            has = true;
        }
    };

    PowerBackend* cpu_be = cpu_backend_.get();
    PowerBackend* mem_be = memory_backend_.get() ? memory_backend_.get() : cpu_backend_.get();
    PowerBackend* sys_be = system_backend_.get();
    if (!sys_be) {
        if (election_.system.available && election_.system.backend == election_.cpu.backend)
            sys_be = cpu_backend_.get();
        else if (election_.system.available && election_.system.backend == election_.memory.backend)
            sys_be = memory_backend_.get();
    }

    auto dispatch_metric = [&](const PowerElection::MetricSource& src,
                                PowerBackend* backend,
                                double& watts, double& joules, bool& has) {
        if (src.derived_mode == PowerDerivedMode::HWMON_TOTAL_MINUS_CPU_SYSIO) {
            compute_hwmon_derived_memory(src, backend, watts, joules, has);
            return;
        }

        switch (src.backend) {
            case PowerBackendType::POWERCAP:
                compute_powercap_metric(src, backend, watts, joules, has);
                break;
            case PowerBackendType::HWMON:
                compute_hwmon_metric(src, backend, watts, joules, has);
                break;
            case PowerBackendType::LM_SENSORS:
                compute_sampled_power_metric(src, PowerBackendType::LM_SENSORS, backend, watts, joules, has);
                break;
            case PowerBackendType::IPMI:
                compute_ipmi_metric(src, backend, watts, joules, has);
                break;
            case PowerBackendType::PERF:
                compute_perf_metric(src, backend, watts, joules, has);
                break;
            case PowerBackendType::NONE:
                break;
        }
    };

    dispatch_metric(election_.cpu, cpu_be, sample.cpu_w, sample.cpu_j, sample.has_cpu);
    dispatch_metric(election_.memory, mem_be, sample.memory_w, sample.memory_j, sample.has_memory);
    dispatch_metric(election_.system, sys_be, sample.system_w, sample.system_j, sample.has_system);

    if (verbosity_ >= 2) {
        std::cout << "    Power measurement (" << std::fixed << std::setprecision(2) << sample.duration_s << "s):\n";
        if (sample.has_cpu)
            std::cout << "      CPU:    " << std::fixed << std::setprecision(2) << sample.cpu_w << " W (" << sample.cpu_j << " J)\n";
        if (sample.has_memory)
            std::cout << "      Memory: " << std::fixed << std::setprecision(2) << sample.memory_w << " W (" << sample.memory_j << " J)\n";
        if (sample.has_system)
            std::cout << "      System: " << std::fixed << std::setprecision(2) << sample.system_w << " W (" << sample.system_j << " J)\n";
    }

    if (verbosity_ >= 1 && election_.system_tdp_w > 0.0 && sample.has_system &&
        sample.system_w >= 0.9 * election_.system_tdp_w) {
        std::cout << "      " << platform::glyph::kWarning << " system " << std::fixed << std::setprecision(2)
                  << sample.system_w << " W >= 90% of TDP cap "
                  << election_.system_tdp_w << " W - likely throttling\n";
    }

    return sample;
}
