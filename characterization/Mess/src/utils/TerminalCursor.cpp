/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "utils/TerminalCursor.h"

#include "platform/Console.h"

namespace terminal {

void hide_cursor() {
    platform::hide_cursor();
}

void show_cursor() {
    platform::show_cursor();
}

void show_cursor_signal_safe() {
    platform::show_cursor_signal_safe();
}

CursorGuard::CursorGuard() {
    hide_cursor();
}

CursorGuard::~CursorGuard() {
    show_cursor();
}

}
