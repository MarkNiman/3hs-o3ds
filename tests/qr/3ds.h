// SPDX-License-Identifier: GPL-3.0-only
// Host substitute for the small part of libctru used in direct/qr/scan.cc.
#pragma once
#include <cassert>
#include <cstdint>
#include <cstdlib>

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using s16 = int16_t;
using s32 = int32_t;
using Handle = int;
using Result = int;

enum { KEY_B = 2, SYSCLOCK_ARM11 = 1000, PORT_CAM1, SELECT_OUT1, SELECT_NONE = 0,
       SIZE_QVGA, CONTEXT_A, OUTPUT_RGB_565, FRAME_RATE_10, GFX_BOTTOM, GFX_LEFT,
       GSP_BGR8_OES, RD_TIMEOUT = 1022 };
enum Mode { GOOD, CANCEL, STALL, EXIT, BUFFER_ERROR, NO_EVENT, NO_RECEIVE };
Mode mode;
u64 ticks;
int handles, cameras, allocations, active, capturing, swaps;
u8 screen[2][320 * 240 * 3];

bool R_SUCCEEDED(Result r) { return r >= 0; }
int R_DESCRIPTION(Result r) { return r & 1023; }
u64 svcGetSystemTick() { return ticks += 20; }
void* linearAlloc(u32 n) { ++allocations; return std::malloc(n); }
void linearFree(void* p) { --allocations; std::free(p); }
Result camInit() { ++cameras; return 0; }
void camExit() { --cameras; }
Result CAMU_SetSize(...) { return 0; }
Result CAMU_SetOutputFormat(...) { return 0; }
Result CAMU_SetFrameRate(...) { return 0; }
Result CAMU_SetAutoExposure(...) { return 0; }
Result CAMU_SetTrimming(...) { return 0; }
Result CAMU_GetMaxBytes(u32* n, ...) { *n = 2560; return 0; }
Result CAMU_SetTransferBytes(...) { return 0; }
Result CAMU_Activate(int v) { active = v; return 0; }
Result CAMU_StartCapture(...) { ++capturing; return 0; }
Result CAMU_StopCapture(...) { --capturing; return 0; }
Result CAMU_ClearBuffer(...) { return 0; }
Result CAMU_GetBufferErrorInterruptEvent(Handle* h, int) {
    if (mode == NO_EVENT) { *h = 888; return -1; }
    *h = 1;
    ++handles;
    return 0;
}
Result CAMU_SetReceiving(Handle*, u16*, int, u32, s16);
void svcCloseHandle(Handle h) { assert(h == 1 || h == 2); --handles; }
bool aptMainLoop() { return mode != EXIT; }
int hidKeysDown() { return mode == CANCEL ? KEY_B : 0; }
int hidKeysHeld() { return 0; }
void hidScanInput() {}
Result svcWaitSynchronizationN(s32* i, Handle* events, int n, bool all, long long ns) {
    assert(n == 2 && events[0] == 1 && events[1] == 2 && !all && ns == 20000000);
    if (mode == STALL) return -2;
    *i = mode == BUFFER_ERROR ? 0 : 1;
    return 0;
}
Result GSPGPU_InvalidateDataCache(...) { return 0; }
u8* gfxGetFramebuffer(...) { return screen[swaps % 2]; }
void gfxFlushBuffers() {}
int gfxGetScreenFormat(...) { return GSP_BGR8_OES; }
void gfxScreenSwapBuffers(...) { ++swaps; }
void gspWaitForVBlank() {}
