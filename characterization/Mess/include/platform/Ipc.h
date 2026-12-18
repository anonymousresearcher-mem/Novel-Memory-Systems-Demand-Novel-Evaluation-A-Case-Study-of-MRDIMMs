/*
 * Copyright (c) 2026, The Authors
 * All rights reserved.
 *
 * This software is part of a blind review submission and is provided
 * solely for review purposes, including reproducing the results of the
 * submission. It may not be copied, modified, or distributed without
 * the explicit permission of the authors.
 */

#ifndef PLATFORM_IPC_H
#define PLATFORM_IPC_H

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace platform {

class FileLock {
public:
    static FileLock acquire(const std::filesystem::path& path);

    FileLock() = default;
    ~FileLock();
    FileLock(FileLock&& other) noexcept;
    FileLock& operator=(FileLock&& other) noexcept;
    FileLock(const FileLock&) = delete;
    FileLock& operator=(const FileLock&) = delete;

    bool valid() const { return handle_ != kInvalid; }
    std::string read_all();
    bool replace_all(const std::string& content);
    bool append(const std::string& content);
    void release();

private:
    static constexpr std::intptr_t kInvalid = -1;
    std::intptr_t handle_ = kInvalid;
};

enum class WaitResult {
    Acquired,
    WouldBlock,
    Failed
};

class Semaphore {
public:
    static Semaphore create_or_open(const std::string& name, unsigned initial = 0);
    static void unlink(const std::string& name);

    Semaphore() = default;
    ~Semaphore();
    Semaphore(Semaphore&& other) noexcept;
    Semaphore& operator=(Semaphore&& other) noexcept;
    Semaphore(const Semaphore&) = delete;
    Semaphore& operator=(const Semaphore&) = delete;

    bool valid() const { return handle_ != kInvalid; }

    bool post();
    WaitResult try_wait();
    void drain();

    void close();

private:
    static constexpr std::intptr_t kInvalid = -1;
    std::intptr_t handle_ = kInvalid;
};

enum class ReceiveStatus {
    Data,
    Timeout,
    Retry,
    Eof,
    Error
};

class MessagePipe {
public:
    static bool create_endpoint(const std::string& path);
    static void destroy_endpoint(const std::string& path);
    static MessagePipe open_reader(const std::string& path);

    MessagePipe() = default;
    ~MessagePipe();
    MessagePipe(MessagePipe&& other) noexcept;
    MessagePipe& operator=(MessagePipe&& other) noexcept;
    MessagePipe(const MessagePipe&) = delete;
    MessagePipe& operator=(const MessagePipe&) = delete;

    bool valid() const { return handle_ != kInvalid; }

    ReceiveStatus receive(char* buffer,
                          std::size_t max_bytes,
                          std::chrono::milliseconds timeout,
                          std::size_t& bytes_read);

    void close();

private:
    static constexpr std::intptr_t kInvalid = -1;
    std::intptr_t handle_ = kInvalid;
};

}

#endif // PLATFORM_IPC_H
