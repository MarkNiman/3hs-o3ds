// SPDX-License-Identifier: GPL-3.0-only
// 3hs O3DS: standalone public-link frontend. No catalog or install privileges.
#include "net/net.hh"
#include "qr/scan.hh"
#include "o3ds_pipe.hh"
#include "sd.hh"
#include "legacy.hh"
#include <3ds.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <algorithm>
#include <array>

extern "C" { u32 __stacksize__ = 256 * 1024; }

namespace {
constexpr const char* sample = "https://download2.erista.me/3hs/3hs.3dsx";
constexpr const char* extensions[] = {"bin", "3dsx", "cia", "zip"};
bool running = true;

void banner() {
    consoleClear();
    std::printf("\x1b[36;1m3hs DIRECT   /   OLD 3DS        v0.1   TEST\x1b[0m\n"
                "------------------------------------------------\n\n");
}
u32 input(u32 mask) {
    while ((running = aptMainLoop())) {
        gspWaitForVBlank();
        hidScanInput();
        u32 keys = hidKeysDown() & mask;
        if (keys) return keys;
    }
    return 0;
}
void wait_back() {
    if (running) {
        std::puts("\nA / B   Back to menu");
        input(KEY_A | KEY_B);
    }
}
bool confirm(const std::string& url, bool bench, int& ext) {
    auto invalid = []{
        banner();
        std::puts("Invalid link. Use https://host/path\nDNS hostname and default port only.");
        wait_back();
        return false;
    };
    if (url.compare(0,8,"https://") != 0 || url.size() > 4096) return invalid();
    for (unsigned char c : url) if (c <= 32 || c > 126 || c == '\\') return invalid();
    auto host = url.substr(8, url.find_first_of("/?#", 8) - 8);
    if (host.empty() || host.size() > 253 ||
        host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") != std::string::npos)
        return invalid();
    auto path = url.substr(0, url.find_first_of("?#"));
    for (int i = 1; i < 4; ++i) {
        std::string suffix = std::string(".") + extensions[i];
        if (path.size() >= suffix.size() && path.compare(path.size()-suffix.size(),suffix.size(),suffix)==0)
            ext = i;
    }
    for (;;) {
        banner();
        std::printf("HTTPS from\n\x1b[36m%s\x1b[0m\n\n", host.c_str());
        std::puts("Links may redirect to another HTTPS host.\nOnly continue if you trust this source.\n");
        if (bench)
            std::puts("Three test downloads of public 3hs.3dsx.\nTemporary data is removed after each run.\nNo app is installed or replaced.");
        else
            std::printf("Save as   < .%-4s >   Left / Right\n\nSD /3ds/3hs-direct/downloads/\nThis only saves a file. No installation.\n", extensions[ext]);
        std::puts("\nA   Start       B   Cancel");
        const u32 key = input(KEY_A | KEY_B | (bench ? 0 : KEY_LEFT | KEY_RIGHT));
        if (!key || key & KEY_B) return false;
        if (key & KEY_A) return true;
        ext = (ext + ((key & KEY_RIGHT) ? 1 : 3)) % 4;
    }
}

// Same block size and file operations as the pipelined path, but on the calling thread.
struct Sync {
    direct::Output& out;
    o3ds::Pipe& pool;
    uint32_t bytes = 0;
    int32_t fail = 0;
    bool valid() const { return pool.valid(); }
    int32_t error() const { return fail; }
    uint32_t queued_bytes() const { return bytes; }
    uint8_t* current() const { return pool.current(); }
    template<class Stop>
    bool commit(uint32_t count, Stop stop) {
        if (stop()) return false;
        fail = out.write(current(), count, bytes);
        if (!fail) bytes += count;
        return !fail;
    }
};

struct Report {
    uint32_t bytes = 0, waits = 0;
    double seconds = 0, body_seconds = 0;
    double speed() const { return seconds > 0 ? bytes / (1024.0 * seconds) : 0; }
    double body_speed() const { return body_seconds > 0 ? bytes / (1024.0 * body_seconds) : 0; }
    void show(const char* mode) const {
        std::printf("%-7s %9.1f %9.1f %7.2f %5lu\n", mode, speed(), body_speed(), seconds, (unsigned long)waits);
    }
};

enum Mode { SyncMode, LegacyMode, PipeMode };
constexpr const char* labels[] = {"Sync", "Legacy", "Pipe"};
class Transfer final : public direct::Target {
    direct::Output file;
    o3ds::Pipe pipe;
    Sync sync{file,pipe};
    o3ds::Collector<> async_buf{pipe};
    o3ds::Collector<Sync> sync_buf{sync};
    direct::Legacy legacy{file,pipe};
    o3ds::Collector<direct::Legacy> old_buf{legacy};
    Mode mode;
    uint32_t persisted() const {
        if (mode == LegacyMode) return legacy.bytes.load();
        return mode == PipeMode ? pipe.written() : sync.bytes;
    }
    uint64_t start=0, first=0, last_ui=0, last_key=0;
    uint32_t received=0;
    uint64_t expected=0;
    bool cancelled=false;
    std::string why;

    static void writer(void* arg) {
        auto& self = *static_cast<Transfer*>(arg);
        if (self.mode == LegacyMode) return self.legacy.drain();
        self.pipe.drain([&](const void* src,uint32_t n,uint32_t offset) {
            return self.file.write(src, n, offset);
        });
    }
    bool begin(uint64_t size) override {
        first = svcGetSystemTick();
        expected = size;
        return file.check_size(size,why);
    }
    bool write(const unsigned char* ptr, size_t n) override {
        if (n > UINT32_MAX - received) { why = "Above FAT32 file limit"; return false; }
        auto stop = [&]{return !progress();};
        bool ok = mode == LegacyMode ? old_buf.append(ptr,n,stop) :
                  mode == PipeMode ? async_buf.append(ptr,n,stop) : sync_buf.append(ptr,n,stop);
        if (ok) received += n;
        return ok;
    }
    bool progress() override {
        if (cancelled || pipe.error() || sync.fail || legacy.error()) return false;
        const u64 now = svcGetSystemTick();
        if (now - last_key >= SYSCLOCK_ARM11 / 40) {
            last_key = now;
            running = aptMainLoop();
            hidScanInput();
            if (!running || ((hidKeysHeld() | hidKeysDown()) & KEY_B)) {
                cancelled = true;
                return false;
            }
        }
        if (now - last_ui >= SYSCLOCK_ARM11 / 4) {
            last_ui = now;
            double sec = double(now - start) / SYSCLOCK_ARM11;
            std::printf("\x1b[7;1HReceived   %9.2f MiB    ",received/1048576.0);
            if (expected) std::printf("%5.1f%%",received * 100.0 / expected);
            std::printf("\nWritten    %9.2f MiB\nAverage    %9.1f KiB/s\nTime       %9.1f s\n",
                persisted() / 1048576.0,
                sec > 0 ? received / (1024.0 * sec) : 0, sec);
        }
        return true;
    }
public:
    explicit Transfer(Mode m) : mode(m) {}
    bool run(const std::string& url, const char* ext, bool keep, Report& result) {
        banner();
        std::printf("%s    /    %s\nHold B to cancel\n", keep ? "SAVE TO SD" : "BENCHMARK",
            labels[mode]);
        if (!pipe.valid()) { std::puts("Cannot allocate 512 KiB"); return false; }
        if (!file.create(ext,why)) { std::puts(why.c_str()); return false; }
        Thread t = nullptr;
        if (mode != SyncMode) {
            s32 priority = 0x30;
            svcGetThreadPriority(&priority,CUR_THREAD_HANDLE);
            t = threadCreate(writer,this,32*1024,priority,-2,false);
            if (!t) { std::puts("Cannot start SD writer"); return false; }
        }
        const bool home = aptIsHomeAllowed(), sleep = aptIsSleepAllowed();
        aptSetHomeAllowed(false);
        aptSetSleepAllowed(false);
        start = svcGetSystemTick();
        std::string error;
        bool ok = direct::fetch(url,*this,error);
        auto stop = [&]{return !progress();};
        if (ok) ok = mode == LegacyMode ? old_buf.flush(stop) :
                     mode == PipeMode ? async_buf.flush(stop) : sync_buf.flush(stop);
        if (t) {
            if (mode == LegacyMode) legacy.finish(ok);
            else pipe.finish(ok);
            threadJoin(t,UINT64_MAX);
            threadFree(t);
        }
        const int32_t io = mode == LegacyMode ? legacy.error() : mode == PipeMode ? pipe.error() : sync.fail;
        const uint32_t saved = persisted();
        if (io == -2) { error = "Legacy: out of memory"; ok = false; }
        else if (io) {
            char buf[60];
            std::snprintf(buf,sizeof buf,"SD write failed: 0x%08lX",(unsigned long)io);
            error = buf;
            ok = false;
        } else if (cancelled) { error = "Cancelled"; ok = false; }
        else if (!why.empty()) { error = why; ok = false; }
        else if (ok && (!received || saved != received || (expected && received != expected))) {
            error = "Incomplete or empty download";
            ok = false;
        }
        ok = file.close(ok,keep,received,error);
        const u64 end = svcGetSystemTick();
        aptSetSleepAllowed(sleep);
        aptSetHomeAllowed(home);
        std::printf("\x1b[13;1H");
        if (!ok) { std::puts(error.empty() ? "Transfer stopped" : error.c_str()); return false; }
        result = {saved,mode == LegacyMode ? legacy.waits : pipe.waits(),double(end-start)/SYSCLOCK_ARM11,double(end-first)/SYSCLOCK_ARM11};
        if (keep) std::printf("Saved %lu bytes\n%s\n\n",(unsigned long)saved,file.final_name.c_str());
        return true;
    }
};

void menu() {
    static unsigned rotation = 0;
    banner();
    std::puts("  A     Scan QR code\n  X     Type HTTPS link\n  Y     Compare SD write modes\n\n  START Exit\n\n"
              "  Public HTTPS files only.\n  Direct mode does not install titles.\n  Keep the console open while downloading.");
#ifdef O3DS_COMBINED
    std::puts("\n  Catalog requires developer API access.\n  Hold X while launching to select it.");
#endif
    u32 key = input(KEY_A | KEY_X | KEY_Y | KEY_START);
    if (!key || key & KEY_START) { running = false; return; }
    const bool bench = key & KEY_Y;
    std::string url;
    if (bench) url = sample;
    else if (key & KEY_A) {
        banner();
        if (!direct::scan_url(url)) { wait_back(); return; }
    } else {
        SwkbdState keyboard;
        char buffer[1025]{};
        swkbdInit(&keyboard,SWKBD_TYPE_NORMAL,2,1024);
        swkbdSetInitialText(&keyboard,"https://");
        swkbdSetHintText(&keyboard,"HTTPS download link");
        if (swkbdInputText(&keyboard,buffer,sizeof buffer) != SWKBD_BUTTON_CONFIRM) return;
        url = buffer;
    }
    int ext = 0;
    if (!confirm(url,bench,ext)) return;
    std::array<Report,3> reports{};
    const unsigned start = bench ? rotation : unsigned(PipeMode);
    for (unsigned i = 0; i < (bench ? 3u : 1u); ++i) {
        auto mode = static_cast<Mode>((start + i) % 3);
        Transfer job(mode);
        if (!job.run(url,bench ? "bin" : extensions[ext],!bench,reports[mode])) {
            wait_back();
            return;
        }
    }
    if (bench) {
        rotation = (rotation + 1) % 3;
        banner();
        std::printf("3hs.3dsx   /   %lu bytes per run\nFirst mode: %s\n\n",
            (unsigned long)reports[0].bytes,labels[start]);
        if (reports[0].bytes != reports[1].bytes || reports[0].bytes != reports[2].bytes) {
            std::puts("Different file sizes. No comparison.");
            wait_back();
            return;
        }
    }
    std::puts("Mode      Total      Body       s  Waits");
    for (unsigned m = bench ? 0 : PipeMode; m <= PipeMode; ++m) reports[m].show(labels[m]);
    std::puts("\nKiB/s   Total includes HTTPS setup.\nBody starts at the first payload.\nWaits = writer queue was full.");
    if (bench) {
        const double old = reports[LegacyMode].speed();
        if (old > 0) std::printf("\nPipe vs Legacy (total)  %+.1f%%\n",
                    (reports[PipeMode].speed()/old-1.0)*100);
        std::puts("Next run rotates order. Short sample only.");
    }
    wait_back();
}
}
#ifdef O3DS_COMBINED
int o3ds_direct_main() {
#else
int main() {
#endif
    gfxInitDefault();
    PrintConsole console;
    consoleInit(GFX_TOP,&console);
    if (direct::net_init()) {
        while (running) menu();
        direct::net_exit();
    } else {
        banner();
        std::puts("Could not start network or open RomFS.\nCheck Wi-Fi and the 3DSX file.");
        wait_back();
    }
    gfxExit();
    return 0;
}

