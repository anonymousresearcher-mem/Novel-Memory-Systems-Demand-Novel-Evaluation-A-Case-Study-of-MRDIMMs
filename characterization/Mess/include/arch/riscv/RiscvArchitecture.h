/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef RISCV_ARCHITECTURE_H
#define RISCV_ARCHITECTURE_H

#include "architecture/Architecture.h"
#include "architecture/ISA.h"

/**
 * @file RiscvArchitecture.h
 * @brief RISC-V architecture plugin.
 */

/** @brief Architecture plugin for RISC-V systems. */
class RiscvArchitecture : public Architecture {
public:
    std::string getName() const override { return "riscv"; }
    bool supports(const CPUCapabilities& caps) const override {
        return caps.arch == CPUArchitecture::RISCV64;
    }

    std::unique_ptr<KernelAssembler> createAssembler(const KernelConfig& config) const override;
    std::unique_ptr<BandwidthCounterStrategy> createCounterStrategy(const CPUCapabilities& caps) const override;
    
    std::vector<std::shared_ptr<ISA>> getSupportedISAs() const override;
    std::shared_ptr<ISA> selectBestISA(const CPUCapabilities& caps) const override;

    double getUpiScalingFactor(const CPUCapabilities&) const override;
};

#endif
