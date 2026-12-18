/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef RESULT_FORMATTER_H
#define RESULT_FORMATTER_H

#include "Measurement.h"
#include "architecture/BandwidthCounterStrategy.h"

#include <string>
#include <sys/types.h>

namespace measurement {

std::string format_bandwidth_output(const BenchmarkResult& result,
                                    const BandwidthCounterSelection& selection,
                                    int bw_bytes_per_cas);

std::string format_latency_output(const BenchmarkResult& result,
                                  pid_t ptrchase_pid,
                                  bool instruction_sampling);

std::string format_power_output(const BenchmarkResult& result);

}

#endif
