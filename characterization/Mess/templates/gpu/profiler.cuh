/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef MESS_GPU_PROFILER_CUH
#define MESS_GPU_PROFILER_CUH

#include <cuda_runtime.h>
#include <cupti.h>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

inline void checkCupti(CUptiResult status, const char* call) {
    if (status == CUPTI_SUCCESS) return;
    const char* message = nullptr;
    cuptiGetResultString(status, &message);
    std::string error = std::string(call) + ": " + (message ? message : "unknown CUPTI error");
    if (status == CUPTI_ERROR_INSUFFICIENT_PRIVILEGES)
        error += " (GPU performance counters are restricted to administrators; see NVreg_RestrictProfilingToAdminUsers)";
    throw std::runtime_error(error);
}

#define CUPTI_CHECK(call) checkCupti((call), #call)

inline void checkCuda(cudaError_t status, const char* call) {
    if (status != cudaSuccess) throw std::runtime_error(std::string(call) + ": " + cudaGetErrorString(status));
}

#define CUDA_CHECK(call) checkCuda((call), #call)

class Profiler {
public:
    explicit Profiler(const std::vector<std::string>& names) : names_(names) {}
    virtual ~Profiler() = default;
    virtual size_t passes() const = 0;
    const std::vector<std::string>& metrics() const { return names_; }
    virtual std::vector<double> measure(const std::function<void(size_t)>& run) = 0;
    virtual void begin_kernel() {}
    virtual void end_kernel() {}

protected:
    std::vector<std::string> names_;
};

#endif
