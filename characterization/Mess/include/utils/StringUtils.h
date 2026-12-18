/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef UTILS_STRING_UTILS_H
#define UTILS_STRING_UTILS_H

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace string_utils {

inline std::string trim(const std::string& value) {
    const size_t first = value.find_first_not_of(" \t\n\v\f\r");
    if (first == std::string::npos) {
        return "";
    }
    const size_t last = value.find_last_not_of(" \t\n\v\f\r");
    return value.substr(first, last - first + 1);
}

inline std::string to_lower(std::string value) {
    for (char& c : value) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return value;
}

inline bool contains_ci(const std::string& haystack, const std::string& needle) {
    if (needle.size() > haystack.size()) return false;
    return std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end(),
        [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); }
    ) != haystack.end();
}

#if defined(_WIN32)
inline std::string shell_quote(const std::string& value) {
    std::string quoted;
    quoted.reserve(value.size() + 2);
    quoted.push_back('"');
    for (char c : value) {
        if (c == '"') {
            quoted += "\\\"";
        } else {
            quoted.push_back(c);
        }
    }
    quoted.push_back('"');
    return quoted;
}
#else
inline std::string shell_quote(const std::string& value) {
    std::string quoted;
    quoted.reserve(value.size() + 2);
    quoted.push_back('\'');
    for (char c : value) {
        if (c == '\'') {
            quoted += "'\\''";
        } else {
            quoted.push_back(c);
        }
    }
    quoted.push_back('\'');
    return quoted;
}
#endif

inline bool parse_int_strict(const std::string& value, int& out) {
    try {
        size_t parsed = 0;
        const int parsed_value = std::stoi(value, &parsed);
        if (parsed != value.size()) {
            return false;
        }
        out = parsed_value;
        return true;
    } catch (...) {
        return false;
    }
}

inline bool parse_int_range(const std::string& token, int& lo, int& hi) {
    try {
        const size_t dash = token.find('-');
        if (dash == std::string::npos) {
            lo = hi = std::stoi(token);
        } else {
            lo = std::stoi(token.substr(0, dash));
            hi = std::stoi(token.substr(dash + 1));
        }
        return true;
    } catch (...) {
        return false;
    }
}

inline bool is_digits(const std::string& value) {
    return !value.empty() && std::all_of(value.begin(), value.end(), [](unsigned char c) { return std::isdigit(c); });
}

inline std::string join(const std::vector<std::string>& items, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out += sep;
        out += items[i];
    }
    return out;
}

inline std::string join(const std::vector<int>& items, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out += sep;
        out += std::to_string(items[i]);
    }
    return out;
}

inline bool contains_word(const std::string& haystack, const std::string& word) {
    const std::string lower = to_lower(haystack);
    const std::string w = to_lower(word);
    if (w.empty()) return false;
    size_t pos = 0;
    while ((pos = lower.find(w, pos)) != std::string::npos) {
        const bool left_ok = (pos == 0) || !std::isalnum(static_cast<unsigned char>(lower[pos - 1]));
        const bool right_ok = (pos + w.size() == lower.size()) ||
                              !std::isalnum(static_cast<unsigned char>(lower[pos + w.size()]));
        if (left_ok && right_ok) return true;
        pos += w.size();
    }
    return false;
}

}

#endif
