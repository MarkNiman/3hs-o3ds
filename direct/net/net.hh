// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace direct {
struct Target {
    virtual ~Target() = default;
    // Size 0 also represents a response with no declared length.
    virtual bool begin(uint64_t size) = 0;
    // Consume or copy bytes before returning. The buffer belongs to curl.
    virtual bool write(const unsigned char* bytes, size_t count) = 0;
    virtual bool progress() = 0;
};

// Single owner. Call before starting downloads and after the last one returns.
bool net_init();
void net_exit();
// True only after the complete HTTPS 200 response has been accepted.
// The caller discards any partial output on false.
bool fetch(const std::string& url, Target& t, std::string& error);
}
