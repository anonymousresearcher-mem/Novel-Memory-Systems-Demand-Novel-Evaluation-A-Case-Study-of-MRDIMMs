/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "platform/Sys.h"

#include <unistd.h>

#ifdef __APPLE__
#include <IOKit/pwr_mgt/IOPMLib.h>
#endif

namespace platform {

int online_cpu_count() {
    const long n = sysconf(_SC_NPROCESSORS_ONLN);
    return (n > 0) ? static_cast<int>(n) : 0;
}

long page_size() {
    const long n = sysconf(_SC_PAGESIZE);
    return (n > 0) ? n : 0;
}

// Unreachable: POSIX uses sysfs and lscpu.
std::vector<CpuPlacement> cpu_placements() {
    return {};
}

// Unreachable: POSIX asks for huge pages with madvise().
bool large_pages_available() {
    return false;
}

// Unreachable: the vendor only selects between two Windows backends.
bool cpu_is_amd() {
    return false;
}

#ifdef __APPLE__
SleepInhibitor::SleepInhibitor() {
    IOPMAssertionID id = kIOPMNullAssertionID;
    if (IOPMAssertionCreateWithName(kIOPMAssertionTypePreventUserIdleSystemSleep, kIOPMAssertionLevelOn,
                                    CFSTR("Mess benchmark run"), &id) == kIOReturnSuccess) {
        assertion_ = id;
    }
}

SleepInhibitor::~SleepInhibitor() {
    if (assertion_ != kIOPMNullAssertionID) IOPMAssertionRelease(assertion_);
}
#else
SleepInhibitor::SleepInhibitor() {}

SleepInhibitor::~SleepInhibitor() {}
#endif

}
