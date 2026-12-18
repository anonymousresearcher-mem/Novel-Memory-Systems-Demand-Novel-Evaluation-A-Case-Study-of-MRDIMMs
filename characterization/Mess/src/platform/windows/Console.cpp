/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#include "platform/Console.h"

#include <windows.h>

#include <csignal>
#include <iostream>

namespace platform {

namespace {

constexpr char kHide[] = "\033[?25l";
constexpr char kShow[] = "\033[?25h";

void (*g_interrupt_fn)(int) = nullptr;

// Runs on an OS-created thread. CTRL_CLOSE gives about 5 seconds before the process dies, so
// this must not block.
BOOL WINAPI console_ctrl_routine(DWORD ctrl_type) {
    switch (ctrl_type) {
        case CTRL_C_EVENT:
        case CTRL_BREAK_EVENT:
        case CTRL_CLOSE_EVENT:
        case CTRL_LOGOFF_EVENT:
        case CTRL_SHUTDOWN_EVENT:
            if (g_interrupt_fn) {
                g_interrupt_fn(SIGINT);
            }
            return TRUE;
        default:
            return FALSE;
    }
}

bool add_console_mode(DWORD std_handle, DWORD flags) {
    const HANDLE h = GetStdHandle(std_handle);
    if (h == nullptr || h == INVALID_HANDLE_VALUE) return false;

    DWORD mode = 0;
    if (!GetConsoleMode(h, &mode)) {
        return false;
    }
    return SetConsoleMode(h, mode | flags) != 0;
}

}

void init_console() {
    // Without ENABLE_VIRTUAL_TERMINAL_PROCESSING escape sequences print literally. Per handle,
    // so stderr needs it too.
    add_console_mode(STD_OUTPUT_HANDLE, ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    add_console_mode(STD_ERROR_HANDLE, ENABLE_VIRTUAL_TERMINAL_PROCESSING);

    SetConsoleOutputCP(CP_UTF8);
}

bool stdout_is_tty() {
    const HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h == nullptr || h == INVALID_HANDLE_VALUE) return false;

    // _isatty() is not equivalent: it also returns true for a character device such as NUL.
    DWORD mode = 0;
    return GetConsoleMode(h, &mode) != 0;
}

void hide_cursor() {
    if (stdout_is_tty()) {
        std::cout << kHide << std::flush;
    }
}

void show_cursor() {
    if (stdout_is_tty()) {
        std::cout << kShow << std::flush;
    }
}

void show_cursor_signal_safe() {
    show_cursor();
}

void install_interrupt_handler(void (*fn)(int)) {
    g_interrupt_fn = fn;
    SetConsoleCtrlHandler(console_ctrl_routine, TRUE);

    std::signal(SIGINT, fn);
    std::signal(SIGTERM, fn);
}

}
