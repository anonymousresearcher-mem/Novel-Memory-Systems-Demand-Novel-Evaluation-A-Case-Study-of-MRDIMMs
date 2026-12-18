/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef PLATFORM_SYSINFOBACKEND_H
#define PLATFORM_SYSINFOBACKEND_H

#include "SystemInfo.h"

namespace platform {

int detect_system_info(system_info* out);
int detect_numa_nodes(si_numa_node* out, int max_nodes);

}

#endif // PLATFORM_SYSINFOBACKEND_H
