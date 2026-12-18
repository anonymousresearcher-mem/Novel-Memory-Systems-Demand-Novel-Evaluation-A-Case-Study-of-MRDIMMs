/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef PLATFORM_CONSOLE_H
#define PLATFORM_CONSOLE_H

#include <string>

namespace platform {

void init_console();
bool stdout_is_tty();
void hide_cursor();
void show_cursor();
void show_cursor_signal_safe();
void install_interrupt_handler(void (*fn)(int));

inline const std::string& clear_line() {
    static const std::string tty_clear = "\r\033[K";
    static const std::string pipe_clear = "\r" + std::string(140, ' ') + "\r";
    return stdout_is_tty() ? tty_clear : pipe_clear;
}

namespace glyph {
#if defined(_WIN32)
constexpr const char* kWarning = "\xE2\x96\xB2";
constexpr const char* kOk      = "\xE2\x88\x9A";
constexpr const char* kFail    = "\xC3\x97";
constexpr const char* kRetry   = "\xC2\xBB";
#else
constexpr const char* kWarning = "\xE2\x9A\xA0";
constexpr const char* kOk      = "\xE2\x9C\x93";
constexpr const char* kFail    = "\xE2\x9C\x97";
constexpr const char* kRetry   = "\xE2\x86\xBA";
#endif
}

}

#endif // PLATFORM_CONSOLE_H
