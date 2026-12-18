/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef X86_ARCHITECTURE_H
#define X86_ARCHITECTURE_H

#include "architecture/Architecture.h"
#include "architecture/ISA.h"

/**
 * @file X86Architecture.h
 * @brief x86 architecture plugin.
 */

/** @brief Architecture plugin for x86 systems. */
class X86Architecture : public Architecture {
public:
    std::string getName() const override { return "x86"; }
    
    bool supports(const CPUCapabilities& caps) const override;

    std::unique_ptr<KernelAssembler> createAssembler(const KernelConfig& config) const override;
    std::unique_ptr<BandwidthCounterStrategy> createCounterStrategy(const CPUCapabilities& caps) const override;
    
    std::vector<std::shared_ptr<ISA>> getSupportedISAs() const override;
    std::shared_ptr<ISA> selectBestISA(const CPUCapabilities& caps) const override;

    double getUpiScalingFactor(const CPUCapabilities& caps) const override;
};

#endif
