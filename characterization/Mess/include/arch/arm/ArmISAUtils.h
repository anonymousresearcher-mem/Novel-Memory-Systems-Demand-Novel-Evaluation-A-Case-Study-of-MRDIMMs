/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */
#ifndef ARM_ISA_UTILS_H
#define ARM_ISA_UTILS_H

#include <array>
#include <string>

#include "SystemDetection.h"
#include "architecture/ISA.h"

namespace arm_isa_utils {

constexpr std::array<int, 4> scalarDataRegisters{{0, 1, 3, 7}};

bool isSVEFamilyMode(ISAMode mode);
bool isNeonPairMode(ISAMode mode);
ISAMode canonicalizePublicMode(ISAMode mode);
int requestedSVEBits(ISAMode mode);
std::string sveModeName(ISAMode mode);
std::string validateTrueSVEMode(ISAMode mode, const CPUCapabilities& caps);
std::string formatUnsupportedTrueSVEMessage(ISAMode mode,
                                            const CPUCapabilities& caps,
                                            const std::string& detail);
std::string compileFlagsForMode(ISAMode mode);

}

#endif
