/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef POINTER_CHASE_TIMING_H
#define POINTER_CHASE_TIMING_H

/** Timing of the same retained pointer-chase loops, with no active calibration. */
struct PointerChaseTiming {
    double thread_ns = 0.0;
    // cycles / thread_ns; zero on platforms without cycle counters.
    double frequency_ghz = 0.0;

    // Returns zero for invalid timing or a nonpositive corrected measurement.
    double latencyNs(double accesses, double tlb_overhead_ns) const;
};

PointerChaseTiming resolve_pointer_chase_timing(double cycles, double thread_ns);

#endif
