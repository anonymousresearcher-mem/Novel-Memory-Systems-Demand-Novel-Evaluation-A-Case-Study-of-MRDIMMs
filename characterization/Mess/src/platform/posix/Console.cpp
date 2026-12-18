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

#include <csignal>
#include <iostream>
#include <unistd.h>

namespace platform {

namespace {

constexpr char kHide[] = "\033[?25l";
constexpr char kShow[] = "\033[?25h";

}

void init_console() {
}

bool stdout_is_tty() {
    return isatty(STDOUT_FILENO) != 0;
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
    if (isatty(STDOUT_FILENO) != 0) {
        ssize_t written = write(STDOUT_FILENO, kShow, sizeof(kShow) - 1);
        (void)written;
    }
}

void install_interrupt_handler(void (*fn)(int)) {
    std::signal(SIGINT, fn);
    std::signal(SIGTERM, fn);
}

}
