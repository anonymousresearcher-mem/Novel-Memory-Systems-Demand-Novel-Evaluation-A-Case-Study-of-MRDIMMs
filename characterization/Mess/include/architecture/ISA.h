/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef ISA_H
#define ISA_H

#include <string>
#include "KernelTypes.h"

/**
 * @file ISA.h
 * @brief Describes one ISA backend exposed by an architecture plugin.
 */

/**
 * @brief Metadata for one ISA mode that can be selected for code generation.
 */
class ISA {
public:
    virtual ~ISA() = default;
    
    virtual ISAMode getMode() const = 0;
    virtual std::string getName() const = 0;
    virtual int getVectorWidthBits() const = 0;
    virtual int getMaxSimdRegisters() const = 0;

};

#endif 
