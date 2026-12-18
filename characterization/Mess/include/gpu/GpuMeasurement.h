/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef GPU_MEASUREMENT_H
#define GPU_MEASUREMENT_H

#include "BenchmarkConfig.h"
#include "SystemDetection.h"
#include <string>
#include <vector>

namespace gpu {
std::vector<std::string> measurement_metrics(const std::vector<std::string>& extra_metrics);
// Output is assigned only after the whole worker sample has been validated.
bool parse_sample(const std::string& line, const std::vector<std::string>& metrics, BenchmarkResult& result, std::string& error);
bool parse_memory(const std::string& ready, GPUInfo& info);
}

#endif
