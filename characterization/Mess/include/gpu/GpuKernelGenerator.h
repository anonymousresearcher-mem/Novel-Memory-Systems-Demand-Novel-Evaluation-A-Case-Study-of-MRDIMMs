/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef GPU_KERNEL_GENERATOR_H
#define GPU_KERNEL_GENERATOR_H

#include "KernelTypes.h"
#include <string>
#include <utility>
#include <vector>

struct BenchmarkConfig;

class GpuKernelGenerator {
public:
    static std::string generate_pointer_chase();
    static const char* mode_name(ExecutionMode mode);
    static std::pair<std::string, std::string> mode_workload(ExecutionMode mode, int minTotalOps, int ratio_pct, const BenchmarkConfig& config);
    static std::string generate_workload(int minTotalOps, int ratio_pct, const KernelConfigMultiSeq& config);
    static std::string generate_workload_table(int minTotalOps, const std::vector<int>& ratios_pct, const std::vector<ExecutionMode>& modes,
                                               const KernelConfigMultiSeq& config);
    static std::string generate_random_workload(int minTotalOps, int ratio_pct, const KernelConfigRand& config);
    static std::string generate_flex_workload(int minTotalOps, int ratio_pct, const KernelConfigMultiSeq& multiseq, const KernelConfigRand& random);

private:
    static std::string generate_multiseq_body(int minTotalOps, int ratio_pct, const KernelConfigMultiSeq& config);
    static std::string generate_random_body(int minTotalOps, int ratio_pct, const KernelConfigRand& config);
    static void computeLoadStoreOps(int minTotalOps, double loadPercentage, int &outTotalOps, int &outLoadOps, int &outStoreOps);
    static std::vector<bool> operationOrder(int totalOps, int targetLoads, int targetStores);
    static std::string genFunctInit();
    static std::string genPauseBlock(int index);
    static std::string loadStoreOpsGen(int totalOps, int targetLoads, int targetStores, const KernelConfigMultiSeq& config);
    static std::string genFunctEnd(int loadOps, int storeOps, const KernelConfigMultiSeq& config);
};

#endif
