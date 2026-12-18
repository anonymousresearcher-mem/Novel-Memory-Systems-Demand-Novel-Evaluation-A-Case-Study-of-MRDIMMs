/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "Measurement.h"
#include "SystemDetection.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <vector>

OutlierDetector::OutlierDetector(const BenchmarkConfig& config)
    : config_(config) {}

namespace {


double bw_threshold_pct(double median_mbps) {

    if (median_mbps >= 20000.0) return  5.0;  // >= 20 GB/s
    if (median_mbps >=  8000.0) return  8.0;  //  8-20 GB/s
    if (median_mbps >=  2000.0) return 12.0;  //  2- 8 GB/s
    return 18.0;                              // <  2 GB/s
}

double lat_threshold_pct(double /*median_ns*/) {
    return 5.0;
}

constexpr double BW_ABS_FLOOR_MBPS = 200.0;
constexpr double LAT_ABS_FLOOR_NS  = 2.0;

}

std::vector<int> OutlierDetector::find_outliers(const std::vector<double>& measurements,
                                                double threshold_pct,
                                                const std::string& unit) const {
    std::vector<int> outliers;
    if (measurements.size() < 3) {
        return outliers;
    }

    std::vector<double> sorted = measurements;
    std::sort(sorted.begin(), sorted.end());
    double median = sorted[sorted.size() / 2];

    const bool is_latency = (unit == "ns");
    const double adaptive_threshold = is_latency ? lat_threshold_pct(median)
                                                 : bw_threshold_pct(median);
    const double abs_floor = is_latency ? LAT_ABS_FLOOR_NS : BW_ABS_FLOOR_MBPS;

    if (config_.verbosity >= 3) {
        std::cout << "    Outlier detection: median=" << std::fixed << std::setprecision(2)
                  << median << " " << unit << ", caller_threshold=" << std::setprecision(1)
                  << threshold_pct << "% -> load_aware=" << std::setprecision(1)
                  << adaptive_threshold << "%, abs_floor=" << std::setprecision(2)
                  << abs_floor << " " << unit << std::endl;
    }

    for (size_t i = 0; i < measurements.size(); ++i) {
        double dev = std::abs(measurements[i] - median);
        double diff_pct = dev / median * 100.0;
        if (diff_pct > adaptive_threshold && dev > abs_floor) {
            outliers.push_back(static_cast<int>(i));
        }
    }

    return outliers;
}

std::vector<int> OutlierDetector::find_outliers(const std::vector<BenchmarkResult>& results,
                                                double threshold_pct) const {
    if (results.size() < 3) {
        return {};
    }

    std::vector<double> bw_values;
    std::vector<double> lat_values;
    bw_values.reserve(results.size());
    lat_values.reserve(results.size());
    for (const auto& result : results) {
        bw_values.push_back(result.bandwidth_mbps);
        lat_values.push_back(result.latency_ns);
    }

    std::vector<int> bw_outliers = find_outliers(bw_values, threshold_pct, "MB/s");
    std::vector<int> lat_outliers = find_outliers(lat_values, threshold_pct, "ns");

    std::vector<int> all_outliers = bw_outliers;
    for (int idx : lat_outliers) {
        if (std::find(all_outliers.begin(), all_outliers.end(), idx) == all_outliers.end()) {
            all_outliers.push_back(idx);
        }
    }

    std::sort(all_outliers.begin(), all_outliers.end());
    return all_outliers;
}
