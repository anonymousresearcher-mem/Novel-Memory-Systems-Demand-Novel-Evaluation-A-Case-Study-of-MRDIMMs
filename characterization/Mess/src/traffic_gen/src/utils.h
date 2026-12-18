/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef TRAFFIC_GEN_UTILS_H
#define TRAFFIC_GEN_UTILS_H

#include <sys/types.h>

void print_usage(char *argv[], char* usage);
int TrafficGen_get_ratio_granularity(void);
void TrafficGen_copy_rw(double *a_array, double *b_array, ssize_t *array_size, int *pause, int rd_percentage, int shift_amount);
int TrafficGen_get_loop_increment(int ratio);

#endif
