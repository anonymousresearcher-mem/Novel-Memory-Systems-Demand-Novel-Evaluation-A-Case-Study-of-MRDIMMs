/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

 #include "measurement/InstructionSamplerFactory.h"
#if !defined(_WIN32)
#include "measurement/instruction_samplers/IntelPebsSampler.h"
#include "measurement/instruction_samplers/ArmSpeSampler.h"
#endif
#include <iostream>
#include <sstream>

std::string InstructionSamplerFactory::backend_name(SamplerBackend b) {
    switch (b) {
        case SamplerBackend::INTEL_PEBS: return "Intel PEBS";
        case SamplerBackend::ARM_SPE:    return "ARM SPE";
        case SamplerBackend::NONE:       return "None";
        case SamplerBackend::AUTO:       return "Auto";
    }
    return "Unknown";
}

SamplerBackend InstructionSamplerFactory::detect_best_backend() {
#if !defined(_WIN32)
    {
        IntelPebsSampler probe(50, 997, 0);
        if (probe.is_available()) return SamplerBackend::INTEL_PEBS;
    }
    {
        ArmSpeSampler probe(50, 4096, 0);
        if (probe.is_available()) return SamplerBackend::ARM_SPE;
    }
#endif
    return SamplerBackend::NONE;
}

std::string InstructionSamplerFactory::availability_diagnostic(CPUArchitecture arch) {
    if (detect_best_backend() != SamplerBackend::NONE) {
        return "";
    }

    std::ostringstream oss;
#if defined(_WIN32)
    (void)arch;
    oss << "Instruction sampling is not available on Windows; drop --inst-lat to use ptr_chase.";
    return oss.str();
#else
    oss << "Instruction sampling not supported on this CPU/Kernel (no PEBS or SPE found)";

    if (arch == CPUArchitecture::ARM64) {
        oss << "\n    ARM SPE diagnostic: " << ArmSpeSampler::availability_diagnostic();
    }

    return oss.str();
#endif
}

std::unique_ptr<InstructionSampler> InstructionSamplerFactory::create(
    SamplerBackend backend,
    uint64_t latency_threshold,
    int sample_rate,
    int verbosity) {

    SamplerBackend resolved = backend;
    if (resolved == SamplerBackend::AUTO) {
        resolved = detect_best_backend();
        if (verbosity >= 1) {
            std::cout << "    Instruction sampler auto-detected: "
                      << backend_name(resolved) << "\n";
        }
    }

#if defined(_WIN32)
    (void)latency_threshold;
    (void)sample_rate;
    if (resolved != SamplerBackend::NONE && verbosity >= 1) {
        std::cerr << "    Warning: instruction sampling is not available on Windows\n";
    }
    return nullptr;
#else
    switch (resolved) {
        case SamplerBackend::INTEL_PEBS: {
            int freq = (sample_rate > 0) ? sample_rate : 997;
            auto s = std::make_unique<IntelPebsSampler>(latency_threshold, freq, verbosity);
            if (s->is_available()) return s;
            if (verbosity >= 1) {
                std::cerr << "    Warning: Intel PEBS requested but not available\n";
            }
            return nullptr;
        }
        case SamplerBackend::ARM_SPE: {
            int period = (sample_rate > 0) ? sample_rate : 4096;
            auto s = std::make_unique<ArmSpeSampler>(latency_threshold, period, verbosity);
            if (s->is_available()) return s;
            if (verbosity >= 1) {
                std::cerr << "    Warning: ARM SPE requested but not available\n";
            }
            return nullptr;
        }
        case SamplerBackend::NONE:
        case SamplerBackend::AUTO:
            return nullptr;
    }
    return nullptr;
#endif
}

