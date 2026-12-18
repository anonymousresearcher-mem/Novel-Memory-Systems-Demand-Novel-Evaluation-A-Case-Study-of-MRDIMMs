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

namespace perf_stat_csv {

struct Row {
    double timestamp = 0.0;
    std::string scope;
    long long value = 0;
    double metric_value = 0.0;
    std::string metric_unit;
    bool has_metric_value = false;
    std::string event_name;
};

bool parse_row(const std::string& line, bool expect_timestamp, Row& row);

long long normalize_row_value(const Row& row, int cache_line_size);

}
