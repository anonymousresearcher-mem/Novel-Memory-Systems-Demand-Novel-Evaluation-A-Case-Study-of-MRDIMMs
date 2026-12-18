/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "architecture/ArchitectureRegistry.h"

ArchitectureRegistry& ArchitectureRegistry::instance() {
    static ArchitectureRegistry instance;
    return instance;
}

void ArchitectureRegistry::registerFactory(std::function<std::unique_ptr<Architecture>()> factory) {
    factories_.push_back(factory);
}

std::unique_ptr<Architecture> ArchitectureRegistry::getArchitecture(const CPUCapabilities& caps) const {
    for (const auto& factory : factories_) {
        auto arch = factory();
        if (arch->supports(caps)) {
            return arch;
        }
    }
    return nullptr;
}
