/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef POWERPC_ASSEMBLER_H
#define POWERPC_ASSEMBLER_H

#include "architecture/KernelAssembler.h"
#include "architecture/ISA.h"
#include <sstream>

/**
 * @file PowerPCAssembler.h
 * @brief PowerPC assembly emitter for generated traffic kernels.
 */

/** @brief Emits PowerPC-specific assembly fragments for generated kernels. */
class PowerPCAssembler : public KernelAssembler {
    KernelConfig config_;
public:
    PowerPCAssembler(const KernelConfig& config) : config_(config) {}

    std::string generateLoad(int offset, int reg) const override;
    std::string generateStore(int offset, int reg) const override;
    std::string generateLoopControl(int increment, int labelId) const override;
    std::string generatePause() const override;
    
    std::string generateHeader() const override;
    std::string generateRegisterSetup() const override;
    std::string generateVectorRegisterInit() const override;
    std::string generateFooter() const override;
    std::string generateAsmStart() const override;
    std::string generateAsmEnd() const override;
    
    std::string getPointerChaseInstruction() const override;
    std::string generatePointerChaseBurstLoop() const override;

    std::string generateNopFile() const override;

    // Random access methods
    std::string generateRandomHeader(const KernelConfigRand& config) const override;
    std::string generateRandomRegisterSetup() const override;
    std::string generateRandomConstantInitialization(const KernelConfigRand& config) const override;
    std::string generateRandomLCGBlock(bool is_read, int reg, const KernelConfigRand& config) const override;
    std::string generateRandomPause() const override;
    std::string generateRandomLoopControl(int increment, int ratio) const override;
    std::string generateRandomClobbers(const KernelConfigRand& config) const override;
    std::string generateRandomAsmEnd(const KernelConfigRand& config) const override;
};

#endif 
