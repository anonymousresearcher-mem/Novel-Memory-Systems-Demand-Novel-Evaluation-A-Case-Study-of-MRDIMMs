/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef PLATFORM_WINDOWS_WINSTRINGS_H
#define PLATFORM_WINDOWS_WINSTRINGS_H

#include <string>

namespace platform {
namespace win {

std::wstring widen(const std::string& s);
std::string narrow(const std::wstring& s);
void append_quoted(std::wstring& out, const std::wstring& arg);

}
}

#endif // PLATFORM_WINDOWS_WINSTRINGS_H
