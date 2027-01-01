// SPDX-License-Identifier: GPL-3.0-only
#include "scan.cc"

Result CAMU_SetReceiving(Handle* h, u16* pixels, int, u32 bytes, s16 unit) {
    assert(unit == 2560 && bytes == 153600 && capturing == 1);
    if (mode == NO_RECEIVE) { *h = 777; return -1; }
    *h = 2;
    ++handles;
    // QR v2-M for https://example.org/foo, one row per word, leftmost bit 0.
    constexpr u32 qr[] = {
        0x1fc337f, 0x1054941, 0x174355d, 0x175ae5d, 0x175455d,
        0x1056641, 0x1fd557f, 0x001b400, 0x1d317f9, 0x0fbea19,
        0x13bb5d5, 0x1ee5108, 0x10d9afd, 0x091e621, 0x1f5dfdf,
        0x16e4eb5, 0x0df21c5, 0x0d13900, 0x1150f7f, 0x091b541,
        0x19fd35d, 0x187675d, 0x1f2b25d, 0x1d8c241, 0x125717f,
    };
    std::memset(pixels, 0xff, bytes);
    for (int y = 0; y < 175; ++y)
        for (int x = 0; x < 175; ++x)
            if ((qr[y / 7] >> (x / 7)) & 1) pixels[(y + 30) * 320 + x + 70] = 0;
    return 0;
}

int main() {
    for (auto scenario : {GOOD, CANCEL, STALL, EXIT, BUFFER_ERROR, NO_EVENT, NO_RECEIVE}) {
        mode = scenario;
        ticks = 0;
        std::string url = "stale";
        assert(direct::scan_url(url) == (scenario == GOOD));
        assert(url == (scenario == GOOD ? "https://example.org/foo" : ""));
        assert(!handles && !cameras && !allocations && !active && !capturing);
        for (auto& buffer : screen) for (u8 byte : buffer) assert(byte == 0);
        if (scenario == STALL) assert(ticks >= 3000 && ticks < 4000);
    }
    using namespace std::string_literals;
    for (const auto& input : {"http://example.org"s, "https://"s, "https:///foo"s,
                              "https://:443"s, "https://login@ex"s, "https://ex\t"s,
                              "https://a\r\n"s, "https://ex\\"s, "https://a b"s, "https://a\0b"s}) {
        quirc_data data{};
        data.payload_len = input.size();
        std::memcpy(data.payload, input.data(), input.size());
        std::string out;
        assert(!direct::read_url(data, out));
    }
    std::puts("OK: QR decode, cancellation, timeout, resource cleanup and URL rejection");
}
