/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef POWER_LABEL_UTILS_H
#define POWER_LABEL_UTILS_H

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>

#include "utils/StringUtils.h"

namespace power_label {

inline int detect_socket_id(const std::string& text, std::initializer_list<const char*> keys) {
    std::string lower = string_utils::to_lower(text);
    for (const char* key : keys) {
        size_t pos = lower.find(key);
        if (pos == std::string::npos) continue;
        size_t q = pos + std::strlen(key);
        int hops = 0;
        while (q < lower.size() && !std::isdigit(static_cast<unsigned char>(lower[q])) && hops < 10) {
            q++;
            hops++;
        }
        if (q < lower.size() && std::isdigit(static_cast<unsigned char>(lower[q]))) {
            return static_cast<int>(std::strtol(lower.c_str() + q, nullptr, 10));
        }
    }
    return -1;
}

}

#endif
