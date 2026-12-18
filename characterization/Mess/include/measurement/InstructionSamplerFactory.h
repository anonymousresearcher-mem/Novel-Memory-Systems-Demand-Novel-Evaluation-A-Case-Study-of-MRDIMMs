/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef INSTRUCTION_SAMPLER_FACTORY_H
#define INSTRUCTION_SAMPLER_FACTORY_H

#include "InstructionSampler.h"
#include "../SystemDetection.h"
#include <memory>
#include <string>

/**
 * @file InstructionSamplerFactory.h
 * @brief Factory helpers for selecting an instruction-sampling backend.
 */

/** @brief Instruction-sampling backends supported by Mess. */
enum class SamplerBackend {
    AUTO,
    INTEL_PEBS,
    ARM_SPE,
    NONE
};

/**
 * @brief Creates and auto-detects instruction-sampling backends.
 */
class InstructionSamplerFactory {
public:
    static std::unique_ptr<InstructionSampler> create(
        SamplerBackend backend = SamplerBackend::AUTO,
        uint64_t latency_threshold = 50,
        int sample_rate = 0,
        int verbosity = 0);

    static SamplerBackend detect_best_backend();

    static std::string backend_name(SamplerBackend b);

    /**
     * @brief Returns a user-facing diagnostic when no backend is available.
     */
    static std::string availability_diagnostic(CPUArchitecture arch);
};

#endif

