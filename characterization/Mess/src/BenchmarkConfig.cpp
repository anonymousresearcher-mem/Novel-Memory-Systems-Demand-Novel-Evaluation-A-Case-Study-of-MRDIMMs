/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "BenchmarkConfig.h"
#include <iostream>
#include <algorithm>
#include <cmath>
#include <sstream>



std::string BenchmarkConfig::get_bind_name() const {
    if (memory_bind_nodes.empty()) {
        return "local";
    }
    
    std::stringstream ss;
    for (size_t i = 0; i < memory_bind_nodes.size(); ++i) {
        ss << memory_bind_nodes[i];
        if (i < memory_bind_nodes.size() - 1) {
            ss << ",";
        }
    }
    return ss.str();
}

void BenchmarkConfig::print_summary(std::ostream& os, bool dry_run) const {
    if (dry_run) {
        return;
    }
    
    os << "Benchmark Configuration:" << std::endl;
    os << "  Memory Bind: " << get_bind_name() << std::endl;

    os << "  Ratios: ";
    if (ratios_pct.empty()) {
        os << "(none)";
    } else {
        for (size_t i = 0; i < ratios_pct.size(); ++i) {
            if (i > 0) os << ", ";
            os << ratios_pct[i] << "%";
        }
    }
    os << std::endl;

    os << "  Pause values: ";
    if (pauses.empty()) {
        if (adaptive_point_count > 0) {
            os << "(adaptive, point-count=" << adaptive_point_count << ")";
        } else {
            os << "(adaptive, tier=" << adaptive_tier << ")";
        }
    } else {
        for (size_t i = 0; i < pauses.size(); ++i) {
            if (i > 0) os << ", ";
            os << pauses[i];
        }
    }
    os << std::endl;

    os << "  Repetitions:" << std::endl;
    os << "    Points: " << point_reps << std::endl;

    os << "  Output:" << std::endl;
    os << "    Verbosity: " << verbosity << std::endl;
}
