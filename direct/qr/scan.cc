// SPDX-License-Identifier: GPL-3.0-or-later
#include "scan.hh"
#include "quirc/quirc.h"
#include <3ds.h>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>

namespace direct {
namespace {
constexpr int width = 320, height = 240;
constexpr u32 frame_bytes = width * height * sizeof(u16);
constexpr u64 scan_ticks = 60ULL * SYSCLOCK_ARM11;
constexpr u64 frame_ticks = 3ULL * SYSCLOCK_ARM11;

bool camera_ok(Result r) {
    if (R_SUCCEEDED(r)) return true;
    std::printf("Camera error 0x%08lX\n", static_cast<unsigned long>(r));
    return false;
}

class Camera {
    bool initialized = false, active = false, capturing = false;
    Handle events[2] = {}; // Buffer error, frame ready.
    u32 transfer = 0;

public:
    u16* pixels = nullptr;

    Camera() = default;
    Camera(const Camera&) = delete;
    Camera& operator=(const Camera&) = delete;

    ~Camera() {
        if (capturing) {
            CAMU_StopCapture(PORT_CAM1);
            CAMU_ClearBuffer(PORT_CAM1);
        }
        for (Handle h : events)
            if (h) svcCloseHandle(h);
        if (active) CAMU_Activate(SELECT_NONE);
        if (initialized) camExit();
        if (pixels) linearFree(pixels);
    }

    bool open() {
        pixels = static_cast<u16*>(linearAlloc(frame_bytes));
        if (!pixels) {
            std::puts("Not enough camera memory.");
            return false;
        }
        if (!camera_ok(camInit())) return false;
        initialized = true;
        if (!camera_ok(CAMU_SetSize(SELECT_OUT1, SIZE_QVGA, CONTEXT_A)) ||
            !camera_ok(CAMU_SetOutputFormat(SELECT_OUT1, OUTPUT_RGB_565, CONTEXT_A)) ||
            !camera_ok(CAMU_SetFrameRate(SELECT_OUT1, FRAME_RATE_10)) ||
            !camera_ok(CAMU_SetAutoExposure(SELECT_OUT1, true)) ||
            !camera_ok(CAMU_SetTrimming(PORT_CAM1, false)) ||
            !camera_ok(CAMU_GetMaxBytes(&transfer, width, height)) ||
            !camera_ok(CAMU_SetTransferBytes(PORT_CAM1, transfer, width, height)) ||
            !camera_ok(CAMU_Activate(SELECT_OUT1))) return false;
        active = true;
        // libctru may populate the event output even if the service failed.
        // Acquire ownership only after a successful request.
        Handle error_event = 0;
        if (!camera_ok(CAMU_GetBufferErrorInterruptEvent(&error_event, PORT_CAM1))) return false;
        events[0] = error_event;
        if (!camera_ok(CAMU_ClearBuffer(PORT_CAM1)) ||
            !camera_ok(CAMU_StartCapture(PORT_CAM1))) return false;
        capturing = true;
        return true;
    }

    bool next_frame(u64 started) {
        const u64 waiting = svcGetSystemTick();
        Handle ready = 0;
        if (!camera_ok(CAMU_SetReceiving(&ready, pixels, PORT_CAM1, frame_bytes,
                                          static_cast<s16>(transfer)))) return false;
        events[1] = ready;
        while (aptMainLoop()) {
            hidScanInput();
            if ((hidKeysDown() | hidKeysHeld()) & KEY_B) return false;
            const u64 now = svcGetSystemTick();
            if (now - started >= scan_ticks || now - waiting >= frame_ticks) {
                std::puts("QR scan timed out.");
                return false;
            }
            s32 index = -1;
            const Result r = svcWaitSynchronizationN(&index, events, 2, false, 20000000LL);
            if (R_DESCRIPTION(r) == RD_TIMEOUT) continue;
            if (!camera_ok(r)) return false;
            svcCloseHandle(events[1]);
            events[1] = 0;
            if (index != 1) {
                std::puts("Camera buffer interrupted. Retry scan.");
                return false;
            }
            return camera_ok(GSPGPU_InvalidateDataCache(pixels, frame_bytes));
        }
        return false;
    }
};

void show_preview(const u8* gray) {
    u8* frame = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, nullptr, nullptr);
    // The LCD stores columns from bottom to top. Write sequentially.
    if (gray) {
        for (int x = 0; x < width; ++x) {
            for (int y = height - 1; y >= 0; --y) {
                const u8 value = gray[y * width + x];
                *frame++ = value;
                *frame++ = value;
                *frame++ = value;
            }
        }
    } else {
        std::memset(frame, 0, width * height * 3);
    }
    gfxFlushBuffers();
    gfxScreenSwapBuffers(GFX_BOTTOM, false);
    gspWaitForVBlank();
}

struct DecodeSpace {
    quirc_code code;
    quirc_data data;
};

// QR codes are untrusted. Do not accept binary, control characters, multiple
// lines, userinfo, backslashes or an empty authority. Network policy belongs
// to the same URL validator used by the keyboard input path.
bool read_url(const quirc_data& data, std::string& out) {
    constexpr int prefix = 8;
    if (data.payload_len <= prefix || data.payload_len > QUIRC_MAX_PAYLOAD ||
        std::memcmp(data.payload, "https://", prefix) != 0) return false;
    int authority_end = data.payload_len;
    for (int i = prefix; i < data.payload_len; ++i) {
        const u8 c = data.payload[i];
        if (c <= 32 || c > 126 || c == '\\') return false;
        if (i < authority_end) {
            if (c == '/' || c == '?' || c == '#') authority_end = i;
            else if (c == '@') return false;
        }
    }
    if (authority_end == prefix || data.payload[prefix] == ':') return false;
    out.assign(reinterpret_cast<const char*>(data.payload), data.payload_len);
    return true;
}
} // namespace

bool scan_url(std::string& out) {
    out.clear();
    if (gfxGetScreenFormat(GFX_BOTTOM) != GSP_BGR8_OES) {
        std::puts("QR preview needs the default bottom screen.");
        return false;
    }
    std::unique_ptr<quirc, decltype(&quirc_destroy)> reader(quirc_new(), quirc_destroy);
    std::unique_ptr<DecodeSpace> scratch(new(std::nothrow) DecodeSpace);
    if (!reader || !scratch || quirc_resize(reader.get(), width, height) < 0) {
        std::puts("Not enough QR memory.");
        return false;
    }
    std::puts("Point rear camera at an HTTPS QR code.\nB: cancel    Timeout: 60 s");
    bool invalid_seen = false;
    {
        Camera camera;
        if (!camera.open()) return false;
        const u64 started = svcGetSystemTick();
        while (camera.next_frame(started)) {
            u8* gray = quirc_begin(reader.get(), nullptr, nullptr);
            for (int i = 0; i < width * height; ++i) {
                const u16 p = camera.pixels[i];
                gray[i] = static_cast<u8>(2 * ((p >> 11) + ((p >> 5) & 63) + (p & 31)));
            }
            show_preview(gray);
            quirc_end(reader.get());
            for (int i = 0; i < quirc_count(reader.get()); ++i) {
                quirc_extract(reader.get(), i, &scratch->code);
                if (quirc_decode(&scratch->code, &scratch->data) != QUIRC_SUCCESS) continue;
                if (read_url(scratch->data, out)) break;
                if (!invalid_seen) std::puts("Use a plain https:// URL.");
                invalid_seen = true;
            }
            if (!out.empty()) break;
        }
    }
    // Erase both preview buffers before returning to the menu.
    show_preview(nullptr);
    show_preview(nullptr);
    return !out.empty();
}
} // namespace direct
