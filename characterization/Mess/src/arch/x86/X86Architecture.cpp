/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/x86/X86Architecture.h"
#include "arch/x86/X86Assembler.h"
#include "arch/x86/counters/IntelSkylakeCounters.h"
#include "arch/x86/counters/IntelSPRCounters.h"
#include "arch/x86/counters/IntelEmeraldRapidsCounters.h"
#include "arch/x86/counters/IntelGraniteRapidsCounters.h"
#include "arch/x86/counters/AmdZenCounters.h"
#include "arch/x86/counters/AmdZen4Counters.h"
#include "arch/x86/counters/AmdZen5Counters.h"
#include "arch/x86/X86Counters.h"
#include "architecture/ArchitectureRegistry.h"
#include "utils/StringUtils.h"
#include <algorithm>
#include <string>

static ArchitectureRegistrar<X86Architecture> x86_registrar;

namespace {

class X86ISA : public ISA {
    ISAMode mode_;
    std::string name_;
    int width_bits_;
    int regs_;
public:
    X86ISA(ISAMode mode, std::string name, int width_bits, int regs)
        : mode_(mode), name_(std::move(name)), width_bits_(width_bits), regs_(regs) {}

    ISAMode getMode() const override { return mode_; }
    std::string getName() const override { return name_; }
    int getVectorWidthBits() const override { return width_bits_; }
    int getMaxSimdRegisters() const override { return regs_; }
};



std::unique_ptr<BandwidthCounterStrategy> makeLatestIntelCounterStrategy() {
    // Keep unknown Intel fallback pinned to latest supported Intel server generation.
    // Update this helper when adding a newer Intel counter implementation.
    return std::make_unique<IntelGraniteRapidsCounters>();
}

std::unique_ptr<BandwidthCounterStrategy> makeLatestAmdCounterStrategy() {
    return std::make_unique<AmdZen5Counters>();
}

}

bool X86Architecture::supports(const CPUCapabilities& caps) const {
    return caps.arch == CPUArchitecture::X86_64;
}

std::unique_ptr<KernelAssembler> X86Architecture::createAssembler(const KernelConfig& config) const {
    return std::make_unique<X86Assembler>(config);
}

std::unique_ptr<BandwidthCounterStrategy> X86Architecture::createCounterStrategy(const CPUCapabilities& caps) const {
    std::string model = caps.model_name;
    
    if (caps.vendor == CPUVendor::INTEL) {
        if (string_utils::contains_ci(model, "granite") || string_utils::contains_ci(model, "gnr")) {
            return std::make_unique<IntelGraniteRapidsCounters>();
        } else if (string_utils::contains_ci(model, "emerald") || string_utils::contains_ci(model, "emr")) {
            return std::make_unique<IntelEmeraldRapidsCounters>();
        } else if (string_utils::contains_ci(model, "sapphire") || string_utils::contains_ci(model, "spr")) {
            return std::make_unique<IntelSPRCounters>();
        } else if (string_utils::contains_ci(model, "skylake")) {
            return std::make_unique<IntelSkylakeCounters>();
        }
        
        return makeLatestIntelCounterStrategy();
        
    } else if (caps.vendor == CPUVendor::AMD) {
        if (string_utils::contains_ci(model, "turin") || string_utils::contains_ci(model, "zen5") || string_utils::contains_ci(model, "zen 5")) {
            return std::make_unique<AmdZen5Counters>();
        } else if (string_utils::contains_ci(model, "genoa") || string_utils::contains_ci(model, "bergamo") || string_utils::contains_ci(model, "zen4") || string_utils::contains_ci(model, "zen 4")) {
            return std::make_unique<AmdZen4Counters>();
        } else if (string_utils::contains_ci(model, "milan") || string_utils::contains_ci(model, "rome") || string_utils::contains_ci(model, "zen3") || string_utils::contains_ci(model, "zen 3") || string_utils::contains_ci(model, "zen2") || string_utils::contains_ci(model, "zen 2")) {
            return std::make_unique<AmdZenCounters>();
        }
        
        return makeLatestAmdCounterStrategy();
    }

    return std::make_unique<X86Counters>();
}

std::vector<std::shared_ptr<ISA>> X86Architecture::getSupportedISAs() const {
    return {
        std::make_shared<X86ISA>(ISAMode::AVX512, "AVX-512", 512, 32),
        std::make_shared<X86ISA>(ISAMode::AVX2,   "AVX2",    256, 16),
        std::make_shared<X86ISA>(ISAMode::AVX,    "AVX",     256, 16),
        std::make_shared<X86ISA>(ISAMode::SSE2,   "SSE2",    128, 16),
        std::make_shared<X86ISA>(ISAMode::SCALAR, "SCALAR",  64,  14)
    };
}

std::shared_ptr<ISA> X86Architecture::selectBestISA(const CPUCapabilities& caps) const {
    auto has = [&](ISAExtension e){ 
        return std::find(caps.extensions.begin(), caps.extensions.end(), e) != caps.extensions.end(); 
    };

    if (has(ISAExtension::AVX2))   return std::make_shared<X86ISA>(ISAMode::AVX2,   "AVX2",    256, 16);
    if (has(ISAExtension::AVX512)) return std::make_shared<X86ISA>(ISAMode::AVX512, "AVX-512", 512, 32);
    if (has(ISAExtension::AVX))    return std::make_shared<X86ISA>(ISAMode::AVX,    "AVX",     256, 16);
    if (has(ISAExtension::SSE2))   return std::make_shared<X86ISA>(ISAMode::SSE2,   "SSE2",    128, 16);
    
    return std::make_shared<X86ISA>(ISAMode::SCALAR, "SCALAR", 64, 14);
}

double X86Architecture::getUpiScalingFactor(const CPUCapabilities& caps) const {
    if (caps.vendor == CPUVendor::INTEL) {
        // Intel UPI typically uses 1 header flit + 8 data flits = 9 flits per 64B cache line
        return 1.0 / 9.0;
    } else if (caps.vendor == CPUVendor::AMD) {
        return 1.0;
    }
    return 1.0;
}
