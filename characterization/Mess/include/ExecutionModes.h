/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef EXECUTION_MODES_H
#define EXECUTION_MODES_H

#include "BenchmarkConfig.h"
#include <cmath>
#include <vector>

inline std::vector<ExecutionMode> enabled_modes(const BenchmarkConfig& config) {
    std::vector<ExecutionMode> modes;
    if (config.generate_multiseq) modes.push_back(ExecutionMode::MULTISEQUENTIAL);
    if (config.generate_random) modes.push_back(ExecutionMode::RANDOM);
    if (config.generate_flex) modes.push_back(ExecutionMode::FLEX);
    return modes;
}

inline const char* mode_directory([[maybe_unused]] ExecutionMode mode) {
    if (mode == ExecutionMode::RANDOM) return "random";
    if (mode == ExecutionMode::FLEX) return "flex";
    return "multisequential";
}

inline std::string flex_split_directory(int split) {
    return std::string(mode_directory(ExecutionMode::FLEX)) + "/flex" + std::to_string(split);
}

inline bool resolve_flex_splits(const BenchmarkConfig& config, int max_split, std::vector<int>& splits) {
    splits.clear();
    if (config.flex_all) {
        for (int split = 0; split <= max_split; ++split) splits.push_back(split);
        return true;
    }
    for (int split : config.flex_splits.empty() ? std::vector<int>{config.flex_cores} : config.flex_splits) {
        splits.push_back(split);
        if (split < 0 || split > max_split) return false;
    }
    return true;
}

inline bool same_point(const BenchmarkResult& result, double ratio_pct, int pause, ExecutionMode mode, int flex_split) {
    return std::abs(result.ratio_pct - ratio_pct) < 1e-9 && result.pause == pause && result.mode == mode && (mode != ExecutionMode::FLEX || result.flex_cores == flex_split);
}

#endif
