// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <charconv>
#include <cstdint>
#include <string_view>
namespace o3ds {
// We only send Range: bytes=<next>-, so a different interval is never safe to append.
inline bool resume_matches(std::string_view value, uint32_t next, uint32_t size) {
    if (!next || next >= size || value.substr(0, 6) != "bytes ") return false;
    value.remove_prefix(6);
    auto number = [&](uint32_t wanted, char delimiter) {
        uint32_t n = 0;
        auto end = value.data() + value.size();
        auto r = std::from_chars(value.data(), end, n);
        if (r.ec != std::errc{} || n != wanted) return false;
        if (!delimiter) return r.ptr == end;
        if (r.ptr == end || *r.ptr != delimiter) return false;
        value.remove_prefix(r.ptr + 1 - value.data());
        return true;
    };
    return number(next, '-') && number(size - 1, '/') && number(size, 0);
}
}
