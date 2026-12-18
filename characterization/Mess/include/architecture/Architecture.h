/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef ARCHITECTURE_H
#define ARCHITECTURE_H

#include <string>
#include <vector>
#include <memory>
#include "SystemDetection.h"
#include "KernelTypes.h"

/**
 * @file Architecture.h
 * @brief Abstract interface implemented by each supported architecture plugin.
 */

class ISA;
class KernelAssembler;
class BandwidthCounterStrategy;

/**
 * @brief Factory and policy interface for one CPU architecture family.
 */
class Architecture {
public:
    virtual ~Architecture() = default;

    virtual std::string getName() const = 0;
    virtual bool supports(const CPUCapabilities& caps) const = 0;

    virtual std::unique_ptr<KernelAssembler> createAssembler(const KernelConfig& config) const = 0;
    virtual std::unique_ptr<BandwidthCounterStrategy> createCounterStrategy(const CPUCapabilities& caps) const = 0;
    
    virtual std::vector<std::shared_ptr<ISA>> getSupportedISAs() const = 0;
    virtual std::shared_ptr<ISA> selectBestISA(const CPUCapabilities& caps) const = 0;
    
    /**
     * @brief Returns the scaling factor needed to convert remote-memory counters into cache-line-equivalent traffic.
     */
    virtual double getUpiScalingFactor(const CPUCapabilities& caps) const = 0;
};

#endif
