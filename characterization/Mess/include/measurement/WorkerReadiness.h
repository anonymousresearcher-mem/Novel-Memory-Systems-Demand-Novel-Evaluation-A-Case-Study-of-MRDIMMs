/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#pragma once

#include <functional>

namespace measurement {
// Stop the batch if readiness times out or a worker exits during initialization.
template<class Manager>
bool wait_for_ready_workers(Manager& manager, int timeout_seconds = 120,
                            std::function<bool()> cancellation_requested = {}) {
    const bool ready = cancellation_requested
        ? manager.wait_for_traffic_gen_ready(timeout_seconds, cancellation_requested)
        : manager.wait_for_traffic_gen_ready(timeout_seconds);
    if (ready &&
        manager.is_traffic_gen_running(manager.active_traffic_gen_pid())) {
        return true;
    }
    manager.kill_all_traffic_gen();
    return false;
}
} // namespace measurement
