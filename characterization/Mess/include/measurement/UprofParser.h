/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#pragma once
#include <string>
#include <vector>

namespace measurement::uprof {
// uProf reports GB/s; Mess wants line counts. One CAS is one cache line.
struct UprofSample {
    double read_gbps  = 0.0;
    double write_gbps = 0.0;
    bool   valid      = false;
};

int count_df_sections(const std::string& text);
UprofSample parse_cumulative(const std::string& text);
std::vector<UprofSample> parse_timeseries(const std::string& text);
} // namespace measurement::uprof
