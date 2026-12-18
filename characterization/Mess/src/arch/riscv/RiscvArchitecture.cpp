/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/riscv/RiscvArchitecture.h"
#include "arch/riscv/RiscvAssembler.h"
#include "arch/riscv/counters/SiFiveCounters.h"
#include "arch/riscv/RiscvCounters.h"
#include "architecture/ArchitectureRegistry.h"
#include "architecture/ISA.h"
#include "utils/StringUtils.h"
#include <algorithm>
#include <string>

namespace {

class RiscvISA : public ISA {
public:
    RiscvISA(ISAMode mode, std::string name, int width_bits, int regs)
        : mode_(mode), name_(std::move(name)), width_bits_(width_bits), regs_(regs) {}

    ISAMode getMode() const override { return mode_; }
    std::string getName() const override { return name_; }
    int getVectorWidthBits() const override { return width_bits_; }
    int getMaxSimdRegisters() const override { return regs_; }

private:
    ISAMode mode_;
    std::string name_;
    int width_bits_;
    int regs_;
};

}

std::unique_ptr<KernelAssembler> RiscvArchitecture::createAssembler(const KernelConfig& config) const {
    return std::make_unique<RiscvAssembler>(config);
}

std::unique_ptr<BandwidthCounterStrategy> RiscvArchitecture::createCounterStrategy(const CPUCapabilities& caps) const {
    if (string_utils::contains_ci(caps.model_name,"fu740") || string_utils::contains_ci(caps.model_name,"hifive")) {
        return std::make_unique<SiFiveCounters>();
    }
    
    if (string_utils::contains_ci(caps.model_name,"sifive")) {
        return std::make_unique<SiFiveCounters>();
    }
    
    return std::make_unique<RiscvCounters>();
}

std::vector<std::shared_ptr<ISA>> RiscvArchitecture::getSupportedISAs() const {
    return {
        std::make_shared<RiscvISA>(ISAMode::RVV1_0, "RVV1.0", 256, 32),
        std::make_shared<RiscvISA>(ISAMode::RVV0_7, "RVV0.7", 256, 32),
        std::make_shared<RiscvISA>(ISAMode::SCALAR, "SCALAR", 64, 16)
    };
}

std::shared_ptr<ISA> RiscvArchitecture::selectBestISA(const CPUCapabilities& caps) const {
    auto has = [&](ISAExtension e) {
        return std::find(caps.extensions.begin(), caps.extensions.end(), e) != caps.extensions.end();
    };

    if (has(ISAExtension::RVV1_0)) {
        return std::make_shared<RiscvISA>(ISAMode::RVV1_0, "RVV1.0", 256, 32);
    }
    if (has(ISAExtension::RVV0_7)) {
        return std::make_shared<RiscvISA>(ISAMode::RVV0_7, "RVV0.7", 256, 32);
    }
    return std::make_shared<RiscvISA>(ISAMode::SCALAR, "SCALAR", 64, 16);
}

double RiscvArchitecture::getUpiScalingFactor(const CPUCapabilities&) const {
    return 1.0;
}

static ArchitectureRegistrar<RiscvArchitecture> riscv_registrar;
