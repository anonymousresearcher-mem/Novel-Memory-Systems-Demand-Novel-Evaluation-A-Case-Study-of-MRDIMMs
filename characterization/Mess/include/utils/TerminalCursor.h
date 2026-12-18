/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef UTILS_TERMINAL_CURSOR_H
#define UTILS_TERMINAL_CURSOR_H

namespace terminal {

void hide_cursor();
void show_cursor();
void show_cursor_signal_safe();

class CursorGuard {
public:
    CursorGuard();
    ~CursorGuard();
    CursorGuard(const CursorGuard&) = delete;
    CursorGuard& operator=(const CursorGuard&) = delete;
};

}

#endif
