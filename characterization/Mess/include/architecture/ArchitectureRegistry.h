/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef ARCHITECTURE_REGISTRY_H
#define ARCHITECTURE_REGISTRY_H

#include <memory>
#include <vector>
#include <functional>
#include "Architecture.h"

/**
 * @file ArchitectureRegistry.h
 * @brief Registration and lookup support for architecture plugins.
 */

/**
 * @brief Global registry of architecture factories.
 */
/**
 * @brief Singleton registry for architecture-specific code generation backends.
 * 
 * Uses a Factory pattern to maintain a list of supported `Architecture` implementations 
 * (e.g., `X86Architecture`, `ArmArchitecture`). During initialization, modules register their 
 * factories here. At runtime, the registry evaluates the detected `CPUCapabilities` to instantiate 
 * the correct architecture plugin capable of producing valid inline assembly and configuring 
 * the appropriate hardware counters.
 */
class ArchitectureRegistry {
public:
    static ArchitectureRegistry& instance();

    void registerFactory(std::function<std::unique_ptr<Architecture>()> factory);
    
    std::unique_ptr<Architecture> getArchitecture(const CPUCapabilities& caps) const;

private:
    ArchitectureRegistry() = default;
    std::vector<std::function<std::unique_ptr<Architecture>()>> factories_;
};

/**
 * @brief Helper that registers an architecture type during static initialization.
 */
template<typename T>
struct ArchitectureRegistrar {
    ArchitectureRegistrar() {
        ArchitectureRegistry::instance().registerFactory([]() {
            return std::make_unique<T>();
        });
    }
};

#endif
