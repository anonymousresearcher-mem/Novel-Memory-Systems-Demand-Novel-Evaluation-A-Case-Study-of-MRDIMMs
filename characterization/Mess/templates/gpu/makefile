# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

CUDA_HOME ?= $(patsubst %/bin/nvcc,%,$(realpath $(shell command -v nvcc)))
CUPTI_HOME ?= $(CUDA_HOME)/extras/CUPTI
NVCC_GENCODE ?= -arch=native
NVCCFLAGS := -std=c++17 $(NVCC_GENCODE) -I"$(CUPTI_HOME)/include"
WORKLOADS := $(patsubst %.cu,%.o,$(wildcard workload_*.cu))

main: main.o $(WORKLOADS)
	nvcc $(NVCC_GENCODE) -o $@ $^ -L"$(CUPTI_HOME)/lib64" -Xlinker -rpath,"$(CUPTI_HOME)/lib64" -lcupti -lcuda

main.o: main.cu kernels.cuh profiler.cuh range_profiler.cuh legacy_profiler.cuh workloads.cuh loopGPU.h
$(WORKLOADS): kernels.cuh loopGPU.h

%.o: %.cu
	nvcc $(NVCCFLAGS) -c $< -o $@

clean:
	rm -f main *.o
