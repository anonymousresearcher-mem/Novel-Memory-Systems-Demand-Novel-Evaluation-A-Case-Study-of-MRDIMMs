/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef PTRCHASE_PERF_HELPER_H
#define PTRCHASE_PERF_HELPER_H

#include <cstdint>

#include "SystemInfo.h"

/**
 * @file PtrchasePerfHelper.h
 * @brief Helpers for selecting and cleaning up pointer-chase perf counters.
 */

namespace ptrchase_perf {

/**
 * @brief Selects the raw TLB events that should be programmed for pointer chase on the host system.
 */
void select_tlb_events_for_ptrchase(const system_info& info,
                                    uint64_t& tlb1_raw,
                                    uint64_t& tlb2_raw,
                                    bool& use_tlb1,
                                    bool& use_tlb2);

} 

#endif 
