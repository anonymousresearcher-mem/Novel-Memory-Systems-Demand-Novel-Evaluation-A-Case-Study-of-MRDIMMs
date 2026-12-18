/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef CAS_SIZE_CALIBRATOR_H
#define CAS_SIZE_CALIBRATOR_H

#include "architecture/BandwidthCounterStrategy.h"

#include <string>
#include <vector>

struct CasSizeCalibration {
    bool attempted = false;
    int bytes_per_cas = 0;
    double read_bytes_per_cas = 0.0;
    double write_bytes_per_cas = 0.0;
    std::string error;
    bool ok() const { return bytes_per_cas > 0 && error.empty(); }
};

int snap_bytes_per_cas(double bytes_per_cas);

CasSizeCalibration summarize_cas_size(double read_bytes, long long read_cas, double write_bytes, long long write_cas);

CasSizeCalibration calibrate_cas_size(const CasCounterSelection& counters, const std::vector<int>& cpus, const std::vector<int>& mem_nodes);

CasSizeCalibration calibrate_strategy_cas_size(BandwidthCounterStrategy& strategy, const std::vector<int>& cpus, const std::vector<int>& mem_nodes);

std::string describe_cas_size_calibration(const CasSizeCalibration& calibration, int bytes_per_cas);

#endif
