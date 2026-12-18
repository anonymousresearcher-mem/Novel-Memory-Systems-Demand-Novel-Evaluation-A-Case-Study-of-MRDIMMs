/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/arm/ArmArchitecture.h"
#include "arch/arm/ArmAssembler.h"
#include "arch/arm/ArmISAUtils.h"
#include "arch/arm/counters/A64FXCounters.h"
#include "arch/arm/counters/Graviton3Counters.h"
#include "arch/arm/counters/NvidiaGraceCounters.h"
#include "arch/arm/counters/AppleSiliconCounters.h"
#include "arch/arm/ArmCounters.h"
#include "architecture/ArchitectureRegistry.h"
#include "SystemDetection.h"
#include "utils/StringUtils.h"
#include <string>

static ArchitectureRegistrar<ArmArchitecture> arm_registrar;

namespace {

class ArmISA : public ISA {
    ISAMode mode_;
    std::string name_;
    int width_bits_;
    int regs_;
public:
    ArmISA(ISAMode mode, std::string name, int width_bits, int regs)
        : mode_(mode), name_(std::move(name)), width_bits_(width_bits), regs_(regs) {}

    ISAMode getMode() const override { return mode_; }
    std::string getName() const override { return name_; }
    int getVectorWidthBits() const override { return width_bits_; }
    int getMaxSimdRegisters() const override { return regs_; }
};

std::shared_ptr<ISA> makeArmISA(ISAMode mode, const std::string& name, int width_bits, int regs) {
    return std::make_shared<ArmISA>(mode, name, width_bits, regs);
}

}

std::unique_ptr<KernelAssembler> ArmArchitecture::createAssembler(const KernelConfig& config) const {
    return std::make_unique<ArmAssembler>(config);
}

std::unique_ptr<BandwidthCounterStrategy> ArmArchitecture::createCounterStrategy(const CPUCapabilities& caps) const {
    if (caps.isAppleSilicon()) {
        return std::make_unique<AppleSiliconCounters>();
    }

    if (string_utils::contains_ci(caps.model_name,"a64fx")) {
        return std::make_unique<A64FXCounters>();
    } else if (string_utils::contains_ci(caps.model_name,"graviton3") || string_utils::contains_ci(caps.model_name,"graviton4")) {
        return std::make_unique<Graviton3Counters>();
    } else if (string_utils::contains_ci(caps.model_name,"grace")) {
        return std::make_unique<NvidiaGraceCounters>(caps);
    }

    if (string_utils::contains_ci(caps.model_name,"fujitsu")) {
        return std::make_unique<A64FXCounters>();
    } else if (string_utils::contains_ci(caps.model_name,"graviton") || string_utils::contains_ci(caps.model_name,"neoverse")) {
        return std::make_unique<Graviton3Counters>();
    } else if (string_utils::contains_ci(caps.model_name,"nvidia")) {
        return std::make_unique<NvidiaGraceCounters>(caps);
    }

    return std::make_unique<ArmCounters>(caps);
}

std::vector<std::shared_ptr<ISA>> ArmArchitecture::getSupportedISAs() const {
    return {
        makeArmISA(ISAMode::SCALAR, "SCALAR", 64, arm_isa_utils::scalarDataRegisters.size()),
        makeArmISA(ISAMode::NEON_NATIVE, "NEON_NATIVE", 128, 32),
        makeArmISA(ISAMode::NEON_PAIR, "NEON_PAIR", 256, 16),
        makeArmISA(ISAMode::SVE, "SVE", 512, 32),
        makeArmISA(ISAMode::SVE128, "SVE128", 128, 32),
        makeArmISA(ISAMode::SVE256, "SVE256", 256, 32),
        makeArmISA(ISAMode::SVE512, "SVE512", 512, 32)
    };
}

std::shared_ptr<ISA> ArmArchitecture::selectBestISA(const CPUCapabilities& /*caps*/) const {
    return makeArmISA(ISAMode::NEON_PAIR, "NEON_PAIR", 256, 16);
}

double ArmArchitecture::getUpiScalingFactor(const CPUCapabilities&) const {
    return 1.0;
}
