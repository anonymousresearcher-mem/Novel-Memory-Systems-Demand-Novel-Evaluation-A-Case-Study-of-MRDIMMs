/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef CODEGEN_H
#define CODEGEN_H

#include "KernelTypes.h"
#include "SystemDetection.h"
#include "SystemInfo.h"
#include "platform/Fs.h"

#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <sstream>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <map>
#include <stdexcept>

/**
 * @file Codegen.h
 * @brief Helpers for generating, materializing, and building traffic-generator kernels.
 */

namespace codegen {

/**
 * @brief Wraps filesystem and shell operations used by kernel code generation.
 */
class BuildManager {
public:
    /** @brief Creates a directory tree if it does not already exist. */
    void EnsureDirectory(const std::string& path) const {
        std::filesystem::create_directories(path);
    }

    /** @brief Creates multiple directory trees in sequence. */
    void EnsureDirectories(std::initializer_list<std::string> dirs) const {
        for (const auto& dir : dirs) {
            EnsureDirectory(dir);
        }
    }

    /**
     * @brief Writes text content to a file.
     * @return `true` on success.
     */
    bool WriteFile(const std::string& path, const std::string& content) const {
        std::ofstream file(path);
        if (!file.is_open()) {
            std::cerr << "ERROR: Failed to write file " << path << std::endl;
            return false;
        }
        file << content;
        return true;
    }

    /**
     * @brief Executes a shell command needed for code generation or builds.
     * @param cmd Command string to execute.
     * @param verbose When true, echoes the command before running it.
     * @return `true` when the command exits successfully.
     */
    bool RunCommand(const std::string& cmd, bool verbose = false) const {
        if (verbose) {
            std::cout << "      - " << cmd << std::endl;
        }
        int ret = system(cmd.c_str());
        if (ret != 0) {
            std::cerr << "ERROR: Command failed (" << cmd << ")" << std::endl;
            return false;
        }
        return true;
    }

    /**
     * @brief Copies a file while overwriting any previous destination.
     * @return `true` on success.
     */
    bool CopyFile(const std::string& from, const std::string& to) const {
        std::error_code ec;
        std::filesystem::copy_file(from, to,
                                   std::filesystem::copy_options::overwrite_existing,
                                   ec);
        if (ec) {
            std::cerr << "ERROR: Failed to copy " << from << " to " << to << ": "
                      << ec.message() << std::endl;
            return false;
        }
        return true;
    }
};

/**
 * @brief Loads code-generation templates and substitutes placeholder values.
 */
class TemplateEngine {
public:
    /**
     * @brief Reads a template file from the given path or from the installed template directory.
     * @throws std::runtime_error When the template cannot be located.
     */
    static std::string Read(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            const std::filesystem::path exe_path = platform::executable_path();
            if (!exe_path.empty()) {
                const std::filesystem::path exe_dir = exe_path.parent_path();
                const std::filesystem::path leaf =
                    std::filesystem::path(filename).filename();
                file.open((exe_dir / ".." / "templates" / leaf).string());
            }
            if (!file.is_open()) {
                throw std::runtime_error("Cannot open template file: " + filename);
            }
        }

        std::stringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }

    /**
     * @brief Replaces `{{key}}` placeholders in a template body.
     * @param template_content Template body to expand.
     * @param replacements Mapping from placeholder keys to replacement values.
     * @return Expanded template content.
     */
    static std::string Replace(const std::string& template_content,
                               const std::map<std::string, std::string>& replacements) {
        std::string result = template_content;
        for (const auto& [key, value] : replacements) {
            std::string placeholder = "{{" + key + "}}";
            size_t pos = 0;
            while ((pos = result.find(placeholder, pos)) != std::string::npos) {
                result.replace(pos, placeholder.length(), value);
                pos += value.length();
            }
        }
        return result;
    }
};

}

class KernelAssembler; 
class Architecture;   

/**
 * @brief Selects the active architecture plugin and emits traffic-generator source files.
 */
class KernelGenerator {
private:
    KernelConfig kernel_config_;
    CPUCapabilities capabilities_;
    
    std::shared_ptr<Architecture> architecture_;
    std::unique_ptr<KernelAssembler> assembler_;

    KernelAssembler* get_assembler();

public:
    /**
     * @brief Builds a generator for the given kernel configuration and host capabilities.
     */
    KernelGenerator(const KernelConfig& config, const CPUCapabilities& capabilities);
    ~KernelGenerator();

    /**
     * @brief Resolves architecture-specific template and utility paths.
     * @return Resolved architecture code-generation configuration.
     */
    ArchitectureConfig setup_architecture_config();
    
    /**
     * @brief Generates the requested kernel sources into an output directory.
     * @param output_dir Destination directory for generated artifacts.
     */
    void generate_kernel(const std::string& output_dir);

    /** @brief Generates one multi-sequential kernel function for a requested ratio. */
    std::string generate_multiseq_function(int ratio);
    /** @brief Generates the full multi-sequential kernel dispatch body. */
    std::string generate_all_multiseq_functions();
    
    /** @brief Generates one random-access kernel function for a requested ratio. */
    std::string generate_random_function(int ratio, const KernelConfigRand& rand_config);
    /** @brief Generates the full random-access kernel dispatch body. */
    std::string generate_all_random_functions(const KernelConfigRand& rand_config);
    
};

#endif
