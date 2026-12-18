/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "arch/arm/ArmISAUtils.h"

#include <algorithm>
#include <sstream>

#include "arch/arm/ArmSVEVLProbe.h"

namespace arm_isa_utils {

bool isSVEFamilyMode(ISAMode mode) {
    return mode == ISAMode::SVE ||
           mode == ISAMode::SVE_MAX ||
           mode == ISAMode::SVE128 ||
           mode == ISAMode::SVE256 ||
           mode == ISAMode::SVE512;
}

bool isNeonPairMode(ISAMode mode) {
    return mode == ISAMode::NEON_PAIR;
}

ISAMode canonicalizePublicMode(ISAMode mode) {
    return (mode == ISAMode::SVE_MAX) ? ISAMode::SVE : mode;
}

int requestedSVEBits(ISAMode mode) {
    switch (canonicalizePublicMode(mode)) {
        case ISAMode::SVE128: return 128;
        case ISAMode::SVE256: return 256;
        case ISAMode::SVE512: return 512;
        default: return 0;
    }
}

std::string sveModeName(ISAMode mode) {
    switch (canonicalizePublicMode(mode)) {
        case ISAMode::SVE: return "SVE";
        case ISAMode::SVE128: return "SVE128";
        case ISAMode::SVE256: return "SVE256";
        case ISAMode::SVE512: return "SVE512";
        default: return "SVE";
    }
}

std::string validateTrueSVEMode(ISAMode mode, const CPUCapabilities& caps) {
    const int requested_bits = requestedSVEBits(mode);
    if (requested_bits <= 0) {
        return "";
    }

    const bool has_sve = std::find(caps.extensions.begin(), caps.extensions.end(), ISAExtension::SVE) != caps.extensions.end();
    if (!has_sve) {
        return formatUnsupportedTrueSVEMessage(mode, caps, "SVE extension is not available");
    }

    const arm_sve_probe::SVEVLProbeResult probe = arm_sve_probe::probeTrueVLRequest(requested_bits);
    if (!probe.supported) {
        return formatUnsupportedTrueSVEMessage(mode, caps, probe.detail);
    }

    return "";
}

std::string formatUnsupportedTrueSVEMessage(ISAMode mode,
                                            const CPUCapabilities& caps,
                                            const std::string& detail) {
    std::ostringstream oss;
    oss << "Requested true-VL mode '" << sveModeName(mode) << "' is not supported on this machine";
    if (!detail.empty()) {
        oss << " (" << detail << ")";
    } else if (caps.sve_vector_bits > 0) {
        oss << " (current SVE VL: " << caps.sve_vector_bits << " bits)";
    }
    return oss.str();
}

std::string compileFlagsForMode(ISAMode mode) {
    switch (canonicalizePublicMode(mode)) {
        case ISAMode::SVE:
        case ISAMode::SVE128:
        case ISAMode::SVE256:
        case ISAMode::SVE512:
            return "-march=armv8-a+sve";
        default:
            return "-march=native";
    }
}

}
