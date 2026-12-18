/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef KERNEL_ASSEMBLER_H
#define KERNEL_ASSEMBLER_H

#include <string>
#include "KernelTypes.h"

/**
 * @file KernelAssembler.h
 * @brief Abstract assembly emitter used by traffic-generator code generation.
 */

/**
 * @brief Emits architecture-specific assembly fragments for generated kernels.
 */
class KernelAssembler {
public:
    virtual ~KernelAssembler() = default;

    virtual std::string generateLoad(int offset, int reg) const = 0;
    virtual std::string generateStore(int offset, int reg) const = 0;
    virtual std::string generateLoopControl(int increment, int labelId) const = 0;
    virtual std::string generatePause() const = 0;
    
    virtual std::string generateHeader() const = 0;
    virtual std::string generateRegisterSetup() const = 0;
    virtual std::string generateVectorRegisterInit() const = 0;
    virtual std::string generateFooter() const = 0;
    virtual std::string generateAsmStart() const = 0;
    virtual std::string generateAsmEnd() const = 0;
    
    virtual std::string getPointerChaseInstruction() const = 0;
    virtual std::string generatePointerChaseBurstLoop() const = 0;

    virtual std::string generateNopFile() const = 0;
    
    // Random access kernel generation methods
    virtual std::string generateRandomHeader(const KernelConfigRand& config) const = 0;
    virtual std::string generateRandomRegisterSetup() const = 0;
    virtual std::string generateRandomConstantInitialization(const KernelConfigRand& config) const = 0;
    virtual std::string generateRandomLCGBlock(bool is_read, int reg, const KernelConfigRand& config) const = 0;
    virtual std::string generateRandomPause() const = 0;
    virtual std::string generateRandomLoopControl(int increment, int ratio) const = 0;
    virtual std::string generateRandomClobbers(const KernelConfigRand& config) const = 0;
    virtual std::string generateRandomAsmEnd(const KernelConfigRand& config) const = 0;
};

#endif
