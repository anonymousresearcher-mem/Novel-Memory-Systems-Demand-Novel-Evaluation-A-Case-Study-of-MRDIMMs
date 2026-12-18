/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef MESS_GPU_KERNELS_CUH
#define MESS_GPU_KERNELS_CUH

#include <cstdint>

#define CACHE_LINE 128
#define dataType uint64_t

struct line {
    struct line *next;
    uint8_t pad[CACHE_LINE - 8];
};

struct ChaseSample {
    uint64_t cursor;
    uint64_t accesses;
    uint64_t cycles;
    uint64_t ns;
};

struct Flags {
    alignas(CACHE_LINE) int start;
    alignas(CACHE_LINE) int end;
    alignas(CACHE_LINE) unsigned chaserSm;
    unsigned trafficSms;
};

struct MessArgs {
    struct line* chase;
    ChaseSample* sample;
    uint64_t windowNs;
    uint64_t settleNs;
    Flags* flags;
    dataType** streamsLD;
    uint64_t loadSlotBytes;
    dataType** streamsST;
    uint64_t storeSlotBytes;
    uint64_t pause;
    uint64_t sectionsLD;
    uint64_t sectionsST;
    int* result;
    uint64_t randomBase;
    unsigned randomLog2Bytes;
    unsigned* flexSmRanks;
    unsigned flexSms;
};

using MessLaunch = void (*)(const MessArgs& args, int blocks, int threads);
using ResidentBlocks = int (*)(int threads);

struct WorkloadVariant {
    const char* mode;
    int ratio;
    uint64_t loadOps;
    uint64_t storeOps;
    MessLaunch launch;
    ResidentBlocks residentBlocks;
};

template <class Kernel>
int resident_blocks(Kernel kernel, int threads) {
    int blocks = 0;
    return cudaOccupancyMaxActiveBlocksPerMultiprocessor(&blocks, kernel, threads, 0) == cudaSuccess ? blocks : 0;
}

#include "loopGPU.h"

static __device__ uint64_t global_timer() {
    uint64_t ns;
    asm volatile("mov.u64 %0, %%globaltimer;" : "=l"(ns));
    return ns;
}

static __device__ void pointer_chase(struct line* chase, ChaseSample* sample, uint64_t window_ns) {
    uint64_t next = sample->cursor;
    uint64_t address = 0;
    uint64_t blocks = 0;
    uint64_t start_ns, end_ns;
    const long long start_clock = clock64();
    asm volatile(
        "{\n\t"
        ".reg .pred more;\n\t"
        ".reg .u64 deadline;\n\t"
        "mov.u64 %3, %%globaltimer;\n\t"
        "add.u64 deadline, %3, %6;\n\t"
        "chase_block:\n\t"
        GPU_PTR_CHASE_LOOP
        "add.u64 %1, %5, %0;\n\t"
        "add.u64 %2, %2, 1;\n\t"
        "mov.u64 %4, %%globaltimer;\n\t"
        "setp.lt.u64 more, %4, deadline;\n\t"
        "@more bra.uni chase_block;\n\t"
        "}"
        : "+l"(next), "+l"(address), "+l"(blocks), "=&l"(start_ns), "=&l"(end_ns)
        : "l"(chase), "l"(window_ns)
        : "memory");
    const long long end_clock = clock64();
    sample->cursor = next;
    sample->accesses = blocks * PTR_CHASE_LOOP_SIZE;
    sample->cycles = end_clock - start_clock;
    sample->ns = end_ns - start_ns;
}

static __device__ bool chase_on_this_sm(const MessArgs& args) {
    __shared__ bool onChaserSm, chaser;
    if (threadIdx.x == 0) {
        unsigned sm;
        asm volatile("mov.u32 %0, %%smid;" : "=r"(sm));
        const unsigned elected = atomicCAS(&args.flags->chaserSm, 0u, sm + 1);
        chaser = elected == 0;
        onChaserSm = chaser || elected == sm + 1;
    }
    __syncthreads();
    if (!onChaserSm) return false;
    if (chaser && threadIdx.x == 0) {
        while (*(volatile int*)&args.flags->start == 0) {}
        for (const uint64_t settled = global_timer() + args.settleNs; global_timer() < settled;) {}
        pointer_chase(args.chase, args.sample, args.windowNs);
        *(volatile int*)&args.flags->end = 1;
        __threadfence();
    }
    return true;
}

static __device__ uint64_t first_pause(const MessArgs& args, uint64_t thread) {
    return args.pause ? (thread * 0x9E3779B97F4A7C15ull >> 32) % args.pause : 0;
}

template <class Workload>
static __device__ void run_multiseq(const MessArgs& args) {
    const uint64_t threadPointer_LD = (uint64_t)args.streamsLD[blockIdx.x] + threadIdx.x * args.loadSlotBytes;
    const uint64_t threadPointer_ST = (uint64_t)args.streamsST[blockIdx.x] + threadIdx.x * args.storeSlotBytes;
    const uint64_t thread = blockIdx.x * (uint64_t)blockDim.x + threadIdx.x;
    const uint64_t firstPause = first_pause(args, thread);
    Workload::run(threadPointer_LD, threadPointer_ST, args.pause, blockDim.x * args.loadSlotBytes,
                  blockDim.x * args.storeSlotBytes, (uint64_t)&args.flags->end, (uint64_t)&args.flags->start,
                  args.sectionsLD, args.sectionsST, firstPause, args.result);
}

template <class Workload>
__global__ void mess(const MessArgs args) {
    if (chase_on_this_sm(args)) return;
    run_multiseq<Workload>(args);
}

static __device__ uint64_t mix(uint64_t value) {
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ull;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBull;
    return value ^ (value >> 31);
}

template <class Workload>
static __device__ void run_random(const MessArgs& args) {
    const uint64_t thread = blockIdx.x * (uint64_t)blockDim.x + threadIdx.x;
    const uint64_t stream = Workload::kLaneBytes ? thread / warpSize : thread;
    const uint64_t lane = Workload::kLaneBytes * (threadIdx.x % warpSize);
    const unsigned shift = 64 - (args.randomLog2Bytes - Workload::kUnitShift);
    Workload::run(args.randomBase + lane, mix(stream + 1), args.pause, (uint64_t)&args.flags->end,
                  (uint64_t)&args.flags->start, first_pause(args, stream), shift, args.result);
}

template <class Workload>
__global__ void mess_random(const MessArgs args) {
    if (chase_on_this_sm(args)) return;
    run_random<Workload>(args);
}

template <class MultiSeq, class Random>
__global__ void mess_flex(const MessArgs args) {
    if (chase_on_this_sm(args)) return;
    __shared__ unsigned rank;
    if (threadIdx.x == 0) {
        unsigned sm;
        asm volatile("mov.u32 %0, %%smid;" : "=r"(sm));
        const unsigned previous = atomicCAS(&args.flexSmRanks[sm], 0u, ~0u);
        if (previous == 0) {
            rank = atomicAdd(&args.flags->trafficSms, 1u) + 1;
            atomicExch(&args.flexSmRanks[sm], rank);
        } else {
            do { rank = atomicAdd(&args.flexSmRanks[sm], 0u); } while (rank == ~0u);
        }
    }
    __syncthreads();
    if (rank <= args.flexSms) run_multiseq<MultiSeq>(args);
    else run_random<Random>(args);
}

#endif
