/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "power/PowerBackend.h"
#include "Utils.h"
#include "utils/SubprocessCapture.h"
#include "utils/StringUtils.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <sstream>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <limits>
#include <set>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>

#ifdef __linux__
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#ifdef __aarch64__
#include <asm/unistd.h>
#endif
#endif

static PowerMetricClass classify_energy_event(const std::string& event) {
    std::string lower = string_utils::to_lower(event);
    if (lower.find("ram") != std::string::npos || lower.find("dram") != std::string::npos)
        return PowerMetricClass::MEMORY;
    if (lower.find("psys") != std::string::npos || lower.find("platform") != std::string::npos)
        return PowerMetricClass::SYSTEM;
    return PowerMetricClass::CPU;
}

static std::string extract_short_name(const std::string& event) {
    std::string name = event;
    size_t slash = name.find('/');
    if (slash != std::string::npos) {
        name = name.substr(slash + 1);
        size_t end_slash = name.find('/');
        if (end_slash != std::string::npos) name = name.substr(0, end_slash);
    }
    return name;
}

#ifdef __linux__
static long perf_event_open_sys(struct perf_event_attr* attr, pid_t pid, int cpu, int group_fd, unsigned long flags) {
    return syscall(__NR_perf_event_open, attr, pid, cpu, group_fd, flags);
}
#endif

static std::vector<std::string> discover_perf_energy_events() {
    std::vector<std::string> events;
    subprocess::Options opts;
    opts.timeout          = std::chrono::seconds(10);
    opts.max_output_bytes = 262144;
    const std::string output = subprocess::run_shell("perf list 2>&1", opts);

    std::istringstream stream(output);
    std::string line;
    while (std::getline(stream, line)) {
        std::string lower = string_utils::to_lower(line);

        if (lower.find("energy") == std::string::npos) continue;
        if (lower.find("power state") != std::string::npos) continue;
        if (lower.find("power saving") != std::string::npos) continue;
        if (lower.find("percentage") != std::string::npos) continue;

        size_t start = line.find_first_not_of(" \t");
        if (start == std::string::npos) continue;
        size_t end = line.find_first_of(" \t[", start);
        if (end == std::string::npos) end = line.size();
        std::string event = line.substr(start, end - start);

        while (!event.empty() && (event.back() == '\n' || event.back() == '\r'))
            event.pop_back();

        if (event.empty()) continue;

        std::string lower_event = string_utils::to_lower(event);
        if (lower_event.find("energy") == std::string::npos) continue;
        if (lower_event.find("gpu") != std::string::npos) continue;

        events.push_back(event);
    }
    return events;
}

 #ifdef __linux__
static int first_cpu_from_allowed_list(const std::string& cpu_list) {
    if (cpu_list.empty()) {
        return -1;
    }

    const size_t comma = cpu_list.find(',');
    const std::string first_token = cpu_list.substr(0, comma);
    const size_t dash = first_token.find('-');
    const std::string first_cpu = first_token.substr(0, dash);

    try {
        return std::stoi(first_cpu);
    } catch (...) {
        return -1;
    }
}

static int read_pid_bound_cpu(pid_t pid) {
    std::ifstream status_file("/proc/" + std::to_string(pid) + "/status");
    if (!status_file.is_open()) {
        return -1;
    }

    std::string line;
    while (std::getline(status_file, line)) {
        if (line.rfind("Cpus_allowed_list:", 0) == 0) {
            return first_cpu_from_allowed_list(line.substr(std::strlen("Cpus_allowed_list:")));
        }
    }
    return -1;
}
#endif

PerfPowerBackend::~PerfPowerBackend() {
    if (measurement_running_ && use_a64fx_raw_energy_) {
        stop_measurement_a64fx_raw();
    } else if (measurement_running_ && perf_pid_ > 0) {
        kill(-perf_pid_, SIGINT);
        int status;
        int retries = 0;
        while (retries < 10) {
            pid_t ret = waitpid(perf_pid_, &status, WNOHANG);
            if (ret == perf_pid_) break;
            usleep(50000);
            retries++;
        }
        if (retries >= 10) {
            kill(-perf_pid_, SIGKILL);
            waitpid(perf_pid_, &status, 0);
        }
        if (!tmp_file_.empty()) unlink(tmp_file_.c_str());
    }
}

bool PerfPowerBackend::is_a64fx_system() {
    return ::is_a64fx_system();
}

bool PerfPowerBackend::test_perf_event(const std::string& event) {
    // The command sleeps for 10 ms; a generous 5 s ceiling catches a hung
    // perf binary while leaving ample headroom for slow systems.
    std::string cmd = "perf stat -e " + event + " -a -- sleep 0.01 2>&1";
    subprocess::Options opts;
    opts.timeout = std::chrono::seconds(5);
    const std::string output = subprocess::run_shell(cmd, opts);

    const bool found_joules        = output.find("Joules") != std::string::npos;
    const bool found_not_supported = output.find("<not supported>") != std::string::npos ||
                                     output.find("<not counted>")   != std::string::npos;
    return found_joules && !found_not_supported;
}

bool PerfPowerBackend::test_a64fx_raw_event(uint64_t config) {
#ifdef __linux__
    struct perf_event_attr attr;
    std::memset(&attr, 0, sizeof(attr));
    attr.size = sizeof(attr);
    attr.type = PERF_TYPE_RAW;
    attr.config = config;
    attr.disabled = 1;
    attr.exclude_kernel = 1;
    attr.exclude_hv = 1;

    const int fd = static_cast<int>(perf_event_open_sys(&attr, 0, -1, -1, 0));
    if (fd < 0) {
        return false;
    }
    ::close(fd);
    return true;
#else
    (void)config;
    return false;
#endif
}

std::vector<PowerChannelInfo> PerfPowerBackend::discover(const std::vector<int>& sockets) {
    channels_.clear();
    use_a64fx_raw_energy_ = false;
    if (sockets.empty()) return channels_;
    const int target_socket = sockets.front();

    if (is_a64fx_system() &&
        test_a64fx_raw_event(0x01e0) &&
        test_a64fx_raw_event(0x03e0) &&
        test_a64fx_raw_event(0x03e8)) {

        
            // This is documented here: https://epicure-hpc.eu/wp-content/uploads/2025/03/A64FX_Technical_presentation_epicure-Feb2025.pdf

        PowerChannelInfo cpu_ch;
        cpu_ch.path = "a64fx_cpu_energy";
        cpu_ch.name = "A64FX CPU (core+L2)";
        cpu_ch.metric_class = PowerMetricClass::CPU;
        cpu_ch.backend = PowerBackendType::PERF;
        cpu_ch.socket_id = target_socket;
        cpu_ch.readable = true;
        cpu_ch.is_energy_counter = true;
        channels_.push_back(cpu_ch);

        PowerChannelInfo mem_ch;
        mem_ch.path = "a64fx_memory_energy";
        mem_ch.name = "A64FX Memory";
        mem_ch.metric_class = PowerMetricClass::MEMORY;
        mem_ch.backend = PowerBackendType::PERF;
        mem_ch.socket_id = target_socket;
        mem_ch.readable = true;
        mem_ch.is_energy_counter = true;
        channels_.push_back(mem_ch);

        PowerChannelInfo sys_ch;
        sys_ch.path = "a64fx_system_energy";
        sys_ch.name = "A64FX System";
        sys_ch.metric_class = PowerMetricClass::SYSTEM;
        sys_ch.backend = PowerBackendType::PERF;
        sys_ch.socket_id = target_socket;
        sys_ch.readable = true;
        sys_ch.is_energy_counter = true;
        channels_.push_back(sys_ch);

        use_a64fx_raw_energy_ = true;
        return channels_;
    }

    std::vector<std::string> candidates = discover_perf_energy_events();

    bool has_cpu = false, has_mem = false, has_sys = false;
    for (const auto& event : candidates) {
        if (!test_perf_event(event)) continue;

        PowerMetricClass mc = classify_energy_event(event);

        if (mc == PowerMetricClass::CPU && has_cpu) continue;
        if (mc == PowerMetricClass::MEMORY && has_mem) continue;
        if (mc == PowerMetricClass::SYSTEM && has_sys) continue;

        PowerChannelInfo ch;
        ch.path = event;
        ch.name = extract_short_name(event);
        ch.metric_class = mc;
        ch.backend = PowerBackendType::PERF;
        ch.readable = true;
        ch.is_energy_counter = true;
        if (mc == PowerMetricClass::SYSTEM) {
            ch.socket_id = -1;
            channels_.push_back(ch);
        } else {
            for (int socket : sockets) {
                ch.socket_id = socket;
                channels_.push_back(ch);
            }
        }

        if (mc == PowerMetricClass::CPU) has_cpu = true;
        else if (mc == PowerMetricClass::MEMORY) has_mem = true;
        else if (mc == PowerMetricClass::SYSTEM) has_sys = true;
    }
    return channels_;
}

void PerfPowerBackend::set_channels(const std::vector<PowerChannelInfo>& channels) {
    channels_ = channels;
    use_a64fx_raw_energy_ = false;
    for (const auto& ch : channels_) {
        if (ch.path.rfind("a64fx_", 0) == 0) {
            use_a64fx_raw_energy_ = true;
            break;
        }
    }
}

void PerfPowerBackend::set_target_pids(const std::vector<platform::ProcessId>& pids) {
    target_pids_.clear();
    for (pid_t pid : pids) {
        if (pid > 0 && std::find(target_pids_.begin(), target_pids_.end(), pid) == target_pids_.end()) {
            target_pids_.push_back(pid);
        }
    }
}

std::string PerfPowerBackend::build_event_string() const {
    std::string result;
    std::set<std::string> seen;
    for (const auto& ch : channels_) {
        if (!seen.insert(ch.path).second) continue;
        if (!result.empty()) result += ",";
        result += ch.path;
    }
    return result;
}

bool PerfPowerBackend::read_energy_snapshot(std::map<std::string, double>& snapshot) {
    snapshot.clear();
    call_count_++;

    if (call_count_ % 2 == 1) {
        start_measurement();
        for (const auto& ch : channels_) {
            snapshot[ch.path] = 0.0;
        }
        return true;
    } else {
        stop_measurement();
        snapshot = results_;
        return !results_.empty();
    }
}

bool PerfPowerBackend::start_measurement() {
    if (measurement_running_) return false;
    if (channels_.empty()) return false;
    ensure_a64fx_pmu_available();
    if (use_a64fx_raw_energy_) {
        return start_measurement_a64fx_raw();
    }

    results_.clear();
    measured_seconds_ = 0.0;
    tmp_file_ = "/tmp/mess_perf_power_" + std::to_string(getpid());
    std::string events = build_event_string();

    perf_pid_ = fork();
    if (perf_pid_ < 0) return false;

    if (perf_pid_ == 0) {
        setpgid(0, 0);
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            close(devnull);
        }
        execlp("env", "env", "LC_ALL=C", "perf", "stat",
               "-e", events.c_str(),
               "-a", "--per-socket",
               "-o", tmp_file_.c_str(),
               "--", "sleep", "86400",
               nullptr);
        _exit(1);
    }

    setpgid(perf_pid_, perf_pid_);
    usleep(50000);

    int status;
    pid_t result = waitpid(perf_pid_, &status, WNOHANG);
    if (result != 0) {
        perf_pid_ = -1;
        return false;
    }

    if (verbosity_ >= 4)
        std::cerr << "      [PERF_POWER] started perf pid=" << perf_pid_ << " events=" << events << "\n";

    measurement_running_ = true;
    return true;
}

bool PerfPowerBackend::stop_measurement() {
    if (!measurement_running_) return false;
    if (use_a64fx_raw_energy_) {
        return stop_measurement_a64fx_raw();
    }
    if (perf_pid_ <= 0) return false;

    kill(-perf_pid_, SIGINT);

    int status;
    int retries = 0;
    while (retries < 20) {
        pid_t ret = waitpid(perf_pid_, &status, WNOHANG);
        if (ret == perf_pid_) break;
        usleep(50000);
        retries++;
    }
    if (retries >= 20) {
        kill(-perf_pid_, SIGKILL);
        waitpid(perf_pid_, &status, 0);
    }

    bool ok = parse_output_file();

    if (verbosity_ >= 4) {
        std::cerr << "      [PERF_POWER] stop: pid=" << perf_pid_ << " parse=" << (ok ? "OK" : "FAIL") << " perf_window=" << measured_seconds_ << "s";
        for (const auto& kv : results_)
            std::cerr << " " << kv.first << "=" << kv.second << "J";
        std::cerr << "\n";
    }

    unlink(tmp_file_.c_str());
    perf_pid_ = -1;
    measurement_running_ = false;
    return ok;
}

bool PerfPowerBackend::parse_output_file() {
    std::ifstream file(tmp_file_);
    if (!file.is_open()) return false;

    std::map<std::string, std::vector<int>> scoped_sockets;
    std::set<std::string> node_wide;
    for (const auto& ch : channels_) {
        if (ch.metric_class == PowerMetricClass::SYSTEM || ch.socket_id < 0) {
            node_wide.insert(ch.path);
        } else {
            scoped_sockets[ch.path].push_back(ch.socket_id);
        }
    }

    std::map<std::string, double> summed;
    std::map<std::string, double> scoped;
    measured_seconds_ = 0.0;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        if (line.find("seconds time elapsed") != std::string::npos) {
            measured_seconds_ = std::max(0.0, std::strtod(line.c_str(), nullptr));
            continue;
        }
        if (string_utils::to_lower(line).find("joule") == std::string::npos) continue;

        std::istringstream tokens(line);
        std::string value_str, unit;
        int socket = -1;
        tokens >> value_str;
        if (value_str.size() > 1 && value_str[0] == 'S' &&
            std::all_of(value_str.begin() + 1, value_str.end(), [](unsigned char c) { return std::isdigit(c); })) {
            socket = std::atoi(value_str.c_str() + 1);
            std::string cpu_count;
            tokens >> cpu_count >> value_str;
        }
        tokens >> unit;
        if (string_utils::to_lower(unit).find("joule") == std::string::npos) continue;

        value_str.erase(std::remove(value_str.begin(), value_str.end(), ','), value_str.end());
        char* endptr = nullptr;
        const double val = std::strtod(value_str.c_str(), &endptr);
        if (endptr == value_str.c_str() || val < 0.0) continue;

        std::string rest;
        std::getline(tokens, rest);
        const std::string rest_lower = string_utils::to_lower(rest);

        for (const auto& ch : channels_) {
            if (rest_lower.find(string_utils::to_lower(ch.path)) == std::string::npos &&
                rest_lower.find(string_utils::to_lower(extract_short_name(ch.path))) == std::string::npos) {
                continue;
            }
            summed[ch.path] += val;
            if (power_socket_in(scoped_sockets[ch.path], socket)) scoped[ch.path] += val;
            break;
        }
    }

    results_.clear();
    for (const auto& [path, total] : summed) {
        auto socket_total = scoped.find(path);
        results_[path] = (!node_wide.count(path) && socket_total != scoped.end()) ? socket_total->second : total;
    }

    return !results_.empty();
}

bool PerfPowerBackend::start_measurement_a64fx_raw() {
#ifdef __linux__
    static const A64FXEventSpec specs[] = {
        {"a64fx_core_raw",   0x01e0},
        {"a64fx_l2_raw",     0x03e0},
        {"a64fx_memory_raw", 0x03e8},
    };

    if (target_pids_.empty()) {
        if (verbosity_ >= 2) {
            std::cerr << "      [PERF_POWER] A64FX raw power measurement needs target PIDs." << std::endl;
        }
        return false;
    }

    results_.clear();
    a64fx_counter_fds_.clear();

    for (pid_t pid : target_pids_) {
        for (const auto& spec : specs) {
            struct perf_event_attr attr;
            std::memset(&attr, 0, sizeof(attr));
            attr.size = sizeof(attr);
            attr.type = PERF_TYPE_RAW;
            attr.config = spec.config;
            attr.disabled = 1;
            attr.inherit = 1;
            attr.exclude_kernel = 1;
            attr.exclude_hv = 1;

            const int fd = static_cast<int>(perf_event_open_sys(&attr, pid, -1, -1, 0));
            if (fd < 0) {
                if (verbosity_ >= 2) {
                    std::cerr << "      [PERF_POWER] Failed to open A64FX raw power event 0x"
                              << std::hex << spec.config << std::dec
                              << " for pid " << pid << ": " << std::strerror(errno) << std::endl;
                }
                for (auto& counter : a64fx_counter_fds_) {
                    if (counter.fd >= 0) {
                        ::close(counter.fd);
                    }
                }
                a64fx_counter_fds_.clear();
                return false;
            }

            A64FXCounterFD counter;
            counter.pid = pid;
            counter.key = spec.key;
            counter.fd = fd;
            a64fx_counter_fds_.push_back(counter);
        }
    }

    for (auto& counter : a64fx_counter_fds_) {
        if (ioctl(counter.fd, PERF_EVENT_IOC_RESET, 0) != 0 ||
            ioctl(counter.fd, PERF_EVENT_IOC_ENABLE, 0) != 0) {
            if (verbosity_ >= 2) {
                std::cerr << "      [PERF_POWER] Failed to start A64FX raw power counter for pid "
                          << counter.pid << ": " << std::strerror(errno) << std::endl;
            }
            for (auto& other : a64fx_counter_fds_) {
                if (other.fd >= 0) {
                    ioctl(other.fd, PERF_EVENT_IOC_DISABLE, 0);
                    ::close(other.fd);
                }
            }
            a64fx_counter_fds_.clear();
            return false;
        }

        uint64_t start_value = 0;
        if (::read(counter.fd, &start_value, sizeof(start_value)) != static_cast<ssize_t>(sizeof(start_value))) {
            if (verbosity_ >= 2) {
                std::cerr << "      [PERF_POWER] Failed to read A64FX raw power start value for pid "
                          << counter.pid << ": " << std::strerror(errno) << std::endl;
            }
            for (auto& other : a64fx_counter_fds_) {
                if (other.fd >= 0) {
                    ioctl(other.fd, PERF_EVENT_IOC_DISABLE, 0);
                    ::close(other.fd);
                }
            }
            a64fx_counter_fds_.clear();
            return false;
        }
        counter.start_value = start_value;
    }

    measurement_running_ = true;
    return true;
#else
    return false;
#endif
}

bool PerfPowerBackend::stop_measurement_a64fx_raw() {
#ifdef __linux__
    static const std::map<std::string, double> kUnits = {
        {"a64fx_core_raw", 8e-9},
        {"a64fx_l2_raw", 32e-9},
        {"a64fx_memory_raw", 256e-9},
    };

    std::map<pid_t, int> pid_to_node;
    std::map<int, int> node_pid_counts;
    for (pid_t pid : target_pids_) {
        const int cpu = read_pid_bound_cpu(pid);
        const int node = (cpu >= 0) ? get_numa_node_of_cpu(cpu) : -1;
        pid_to_node[pid] = node;
        if (node >= 0) {
            node_pid_counts[node] += 1;
        }
    }

    double core_j = 0.0;
    double l2_j = 0.0;
    double mem_j = 0.0;
    bool any = false;

    for (auto& counter : a64fx_counter_fds_) {
        if (counter.fd < 0) {
            continue;
        }

        ioctl(counter.fd, PERF_EVENT_IOC_DISABLE, 0);

        uint64_t stop_value = 0;
        if (::read(counter.fd, &stop_value, sizeof(stop_value)) == static_cast<ssize_t>(sizeof(stop_value))) {
            const uint64_t delta = (stop_value >= counter.start_value)
                ? (stop_value - counter.start_value)
                : (std::numeric_limits<uint64_t>::max() - counter.start_value + stop_value + 1ULL);

            double joules = static_cast<double>(delta) * kUnits.at(counter.key);
            const auto node_it = pid_to_node.find(counter.pid);
            const int node = (node_it != pid_to_node.end()) ? node_it->second : -1;
            const auto count_it = node_pid_counts.find(node);
            const int sharers = (count_it != node_pid_counts.end() && count_it->second > 0) ? count_it->second : 1;

            // A64FX exposes L2 and HBM energy through per-core PMU events even though
            // those domains are shared at CMG scope. Correct by de-duplicating within
            // the set of monitored workers on the same NUMA/CMG node.
            if ((counter.key == "a64fx_l2_raw" || counter.key == "a64fx_memory_raw") && sharers > 1) {
                joules /= static_cast<double>(sharers);
            }

            if (counter.key == "a64fx_core_raw") {
                core_j += joules;
            } else if (counter.key == "a64fx_l2_raw") {
                l2_j += joules;
            } else if (counter.key == "a64fx_memory_raw") {
                mem_j += joules;
            }
            any = true;
        }

        ::close(counter.fd);
        counter.fd = -1;
    }

    a64fx_counter_fds_.clear();
    measurement_running_ = false;

    if (!any) {
        return false;
    }

    results_["a64fx_cpu_energy"] = core_j + l2_j;
    results_["a64fx_memory_energy"] = mem_j;
    results_["a64fx_system_energy"] = core_j + l2_j + mem_j;
    return true;
#else
    return false;
#endif
}
