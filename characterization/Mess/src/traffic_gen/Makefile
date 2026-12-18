# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.
CC = gcc
MPICC = mpicc



UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
    OMP_FLAG = 
    OMP_LIB = 
else
    OMP_FLAG = -fopenmp
    OMP_LIB = -lrt -fopenmp
endif

CFLAGS = -march=native -Wall $(OMP_FLAG)
LDFLAGS = -pthread $(OMP_LIB)




SRCDIR=src
BUILDDIR=build

PRG_SUFFIX=.x
TARGET?=traffic_gen$(PRG_SUFFIX)

all: init $(TARGET)

.PHONY: all init clean

init:
	mkdir -p $(BUILDDIR)

$(BUILDDIR)/nop.o: $(SRCDIR)/nop.c
	mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILDDIR)/utils.o: $(SRCDIR)/utils.c
	mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) -Wno-unused-but-set-variable -O0 -c $< -o $@

$(TARGET): $(BUILDDIR)/nop.o $(BUILDDIR)/utils.o
	$(MPICC) $(CFLAGS) $(MPICC_FLAGS) -O0 $(LDFLAGS) $^ -o $@

$(BUILDDIR)/traffic_gen_multiseq_c.o: $(SRCDIR)/traffic_gen.c
	mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) -O0 -c $< -o $@

traffic_gen_multiseq$(PRG_SUFFIX): $(BUILDDIR)/nop.o $(BUILDDIR)/utils.o $(BUILDDIR)/traffic_gen_multiseq_c.o
	$(CC) $(CFLAGS) -O0 $(LDFLAGS) $^ -o $@

traffic_gen_rand$(PRG_SUFFIX): $(BUILDDIR)/nop.o $(BUILDDIR)/utils.o $(BUILDDIR)/traffic_gen_multiseq_c.o
	$(CC) $(CFLAGS) -O0 $(LDFLAGS) $^ -o $@

clean:
	rm -f $(BUILDDIR)/*.o *.x
