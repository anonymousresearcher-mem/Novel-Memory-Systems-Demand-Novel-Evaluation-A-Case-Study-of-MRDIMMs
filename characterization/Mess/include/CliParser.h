/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef CLI_PARSER_H
#define CLI_PARSER_H

#include "BenchmarkConfig.h"
#include <string>
#include <vector>

/**
 * @file CliParser.h
 * @brief Command-line parser for the `mess` benchmark binary.
 */

/**
 * @brief Parses Mess CLI arguments into a @ref BenchmarkConfig instance.
 */
class CLIParser {
private:
    /**
     * @brief Describes one command-line option for help generation and parsing.
     */
    struct OptionSpec {
        std::string short_opt;   /**< Short option form, including leading dash. */
        std::string long_opt;    /**< Long option form, including leading dashes. */
        bool has_arg;            /**< Whether the option expects a following argument. */
        std::string metavar;     /**< Placeholder name shown in help output. */
        std::string description; /**< Human-readable help text. */
    };

    std::vector<OptionSpec> specs_;

    bool parse_bind(const std::string& s, std::vector<int>& out);
    bool expand_core_list(const std::string& s, std::vector<std::string>& out);
    bool parse_flex_splits(const std::string& s, std::vector<int>& out);
    bool parse_ratios(const std::string& s, std::vector<double>& out);
    bool parse_pauses(const std::string& s, std::vector<int>& out);
    void print_usage(const char* argv0);

public:
    /** @brief Creates the parser and registers supported options. */
    CLIParser();
    ~CLIParser() = default;

    /**
     * @brief Parses the provided argv vector into a benchmark configuration.
     * @param argc Argument count.
     * @param argv Argument vector.
     * @param config Configuration object updated in place.
     * @return `true` on successful parsing.
     */
    bool parse(int argc, char** argv, BenchmarkConfig& config);

    /**
     * @brief Prints the full help text.
     * @param argv0 Program name used in usage examples.
     */
    void print_help(const char* argv0);
    
    /**
     * @brief Prints the resolved run configuration together with environment checks.
     * @param config Parsed benchmark configuration.
     * @param perf_accessible Whether performance counters are currently usable.
     * @param paranoid_level Current `perf_event_paranoid` level.
     * @param tlb_ok Whether the TLB calibration step succeeded.
     * @param tlb_latency_ns Measured TLB-hit latency in nanoseconds.
     */
    void display_configuration(const BenchmarkConfig& config, 
                             bool perf_accessible, 
                             int paranoid_level, 
                             bool tlb_ok, 
                             double tlb_latency_ns) const;
};

#endif
