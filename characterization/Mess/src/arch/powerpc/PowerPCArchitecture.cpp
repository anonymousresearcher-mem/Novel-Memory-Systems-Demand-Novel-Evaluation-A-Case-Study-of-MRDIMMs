/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/powerpc/PowerPCArchitecture.h"
#include "arch/powerpc/PowerPCAssembler.h"
#include "arch/powerpc/PowerPCCounters.h"
#include "architecture/ArchitectureRegistry.h"
#include "architecture/ISA.h"
#include <algorithm>

namespace {

class PowerPCISA : public ISA {
public:
    PowerPCISA(ISAMode mode, std::string name, int width_bits, int regs)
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

std::unique_ptr<KernelAssembler> PowerPCArchitecture::createAssembler(const KernelConfig& config) const {
    return std::make_unique<PowerPCAssembler>(config);
}

std::unique_ptr<BandwidthCounterStrategy> PowerPCArchitecture::createCounterStrategy(const CPUCapabilities&) const {
    return std::make_unique<PowerPCCounters>();
}

std::vector<std::shared_ptr<ISA>> PowerPCArchitecture::getSupportedISAs() const {
    return {
        std::make_shared<PowerPCISA>(ISAMode::VSX, "VSX", 128, 64),
        std::make_shared<PowerPCISA>(ISAMode::VMX, "VMX", 128, 32),
        std::make_shared<PowerPCISA>(ISAMode::SCALAR, "SCALAR", 64, 16)
    };
}

std::shared_ptr<ISA> PowerPCArchitecture::selectBestISA(const CPUCapabilities& caps) const {
    auto has = [&](ISAExtension e) {
        return std::find(caps.extensions.begin(), caps.extensions.end(), e) != caps.extensions.end();
    };

    if (has(ISAExtension::VSX)) {
        return std::make_shared<PowerPCISA>(ISAMode::VSX, "VSX", 128, 64);
    }
    if (has(ISAExtension::VMX)) {
        return std::make_shared<PowerPCISA>(ISAMode::VMX, "VMX", 128, 32);
    }
    return std::make_shared<PowerPCISA>(ISAMode::SCALAR, "SCALAR", 64, 16);
}

double PowerPCArchitecture::getUpiScalingFactor(const CPUCapabilities&) const {
    return 1.0;
}

static ArchitectureRegistrar<PowerPCArchitecture> powerpc_registrar;
