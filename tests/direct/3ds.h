// SPDX-License-Identifier: GPL-3.0-only
// Native stand-in for the services used by direct/main.cc and direct/sd.hh.
#pragma once
#include <cassert>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <semaphore>
#include <string>
#include <thread>
#include <vector>

using u8 = uint8_t;
using u32 = uint32_t;
using s32 = int32_t;
using u64 = uint64_t;
using Handle = int;
using Result = int;
using FS_Archive = int;
using FS_Path = std::string;
using Thread = std::thread*;
using RecursiveLock = std::recursive_mutex;
struct LightSemaphore : std::counting_semaphore<8> {
    LightSemaphore() : std::counting_semaphore<8>(0) {}
};
void LightSemaphore_Init(LightSemaphore* s, int n, int) { if (n) s->release(n); }
void LightSemaphore_Acquire(LightSemaphore* s, int) { s->acquire(); }
int LightSemaphore_TryAcquire(LightSemaphore* s, int) { return !s->try_acquire(); }
void LightSemaphore_Release(LightSemaphore* s, int) { s->release(); }
void RecursiveLock_Init(RecursiveLock*) {}
void RecursiveLock_Lock(RecursiveLock* s) { s->lock(); }
void RecursiveLock_Unlock(RecursiveLock* s) { s->unlock(); }

enum { KEY_A=1, KEY_B=2, KEY_X=4, KEY_Y=8, KEY_START=16, KEY_LEFT=32, KEY_RIGHT=64,
       GFX_TOP, SWKBD_TYPE_NORMAL, SWKBD_BUTTON_CONFIRM, PATH_ASCII, PATH_EMPTY,
       ARCHIVE_SDMC, FS_OPEN_READ, FS_OPEN_WRITE, CUR_THREAD_HANDLE };
constexpr u64 SYSCLOCK_ARM11=1000;
namespace mock {
enum Fault { None, Network, Short, Write, Flush, Rename, NoSpace, Cancel, ThreadFail, Truncate };
Fault fault;
std::map<std::string,std::vector<u8>> files;
std::string opened;
std::deque<u32> keys;
int archives, threads;
bool home=true, sleep_ok=true;
}
Thread threadCreate(void(*fn)(void*), void* p, int, int, int, bool) {
    if (mock::fault == mock::ThreadFail) return nullptr;
    ++mock::threads;
    return new std::thread(fn,p);
}
void threadJoin(Thread t, u64) { t->join(); }
void threadFree(Thread t) { delete t; --mock::threads; }
void svcGetThreadPriority(...) {}
u64 svcGetSystemTick() { static u64 now; return ++now; }
u64 osGetTime() { return 1000; }
bool aptMainLoop() { return true; }
bool aptIsHomeAllowed() { return mock::home; }
bool aptIsSleepAllowed() { return mock::sleep_ok; }
void aptSetHomeAllowed(bool b) { mock::home=b; }
void aptSetSleepAllowed(bool b) { mock::sleep_ok=b; }
void hidScanInput() {}
u32 hidKeysHeld() { return mock::fault==mock::Cancel ? KEY_B : 0; }
u32 hidKeysDown() {
    if (!mock::home || mock::keys.empty()) return 0;
    u32 key=mock::keys.front();
    mock::keys.pop_front();
    return key;
}
struct PrintConsole {};
struct SwkbdState {};
void consoleClear() {}
void consoleInit(...) {}
void gspWaitForVBlank() {}
void gfxInitDefault() {}
void gfxExit() {}
void swkbdInit(...) {}
void swkbdSetInitialText(...) {}
void swkbdSetHintText(...) {}
int swkbdInputText(...) { return 0; }

bool R_FAILED(Result r) { return r<0; }
bool R_SUCCEEDED(Result r) { return r>=0; }
FS_Path fsMakePath(int, const char* s) { return s; }
Result FSUSER_OpenArchive(FS_Archive*,int,FS_Path) { ++mock::archives; return 0; }
void FSUSER_CloseArchive(int) { --mock::archives; }
Result FSUSER_OpenDirectory(Handle*,int,FS_Path) { return 0; }
void FSDIR_Close(int) {}
Result FSUSER_CreateDirectory(int,FS_Path,int) { return 0; }
Result FSUSER_GetFreeBytes(u64* n,int) {
    *n=mock::fault==mock::NoSpace ? 0 : UINT32_MAX;
    return 0;
}
Result FSUSER_CreateFile(int,FS_Path p,int,int) {
    return mock::files.try_emplace(p).second ? 0 : -1;
}
Result FSUSER_OpenFile(Handle* h,int,FS_Path p,int,int) {
    if (!mock::files.count(p)) return -1;
    assert(mock::opened.empty());
    mock::opened=p;
    *h=1;
    return 0;
}
Result FSFILE_Write(int,u32* n,u32 offset,const void* src,u32 count,int) {
    auto& dst=mock::files.at(mock::opened);
    assert(offset==dst.size());
    if (offset && mock::fault==mock::Write) return -3;
    *n=count-(offset && mock::fault==mock::Short);
    auto* data=static_cast<const u8*>(src);
    dst.insert(dst.end(),data,data+*n);
    return 0;
}
Result FSFILE_Flush(int) { return mock::fault==mock::Flush ? -1 : 0; }
Result FSFILE_GetSize(int,u64* n) { *n=mock::files.at(mock::opened).size(); return 0; }
Result FSFILE_Close(int) { assert(!mock::opened.empty()); mock::opened.clear(); return 0; }
Result FSUSER_DeleteFile(int,FS_Path p) {
    assert(mock::opened.empty() && p.ends_with(".part"));
    return mock::files.erase(p) ? 0 : -1;
}
Result FSUSER_RenameFile(int,FS_Path p,int,FS_Path dest) {
    assert(mock::opened.empty() && !mock::files.count(dest));
    if (mock::fault==mock::Rename) return -1;
    mock::files[dest]=std::move(mock::files.at(p));
    mock::files.erase(p);
    return 0;
}
