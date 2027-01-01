// 3hs O3DS, GPL-3.0-or-later. Host-only tests with an in-memory sink.
#include "o3ds_pipe.hh"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

using o3ds::Pipe;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
#define CHECK(expr) do { if (!(expr)) { \
    std::fprintf(stderr, "pipe.cc:%d: %s\n", __LINE__, #expr); \
    std::abort(); \
} } while (0)

constexpr auto running = [] { return false; };

static void await(const std::atomic<bool>& flag) {
    const auto deadline = Clock::now() + 3s;
    while (!flag.load()) {
        CHECK(Clock::now() < deadline);
        std::this_thread::yield();
    }
}

static void stream(bool fragmented) {
    constexpr uint32_t total = 32 * Pipe::capacity + 73;
    std::vector<uint8_t> expected(total);
    uint32_t state = 17;
    for (auto& byte : expected) {
        state = 1664525u * state + 1013904223u;
        byte = static_cast<uint8_t>(state >> 24);
    }
    Pipe pipe;
    CHECK(pipe.valid());
    uint32_t seen = 0;
    const auto start = Clock::now();
    std::thread writer([&] {
        pipe.drain([&](const uint8_t* data, uint32_t size, uint32_t offset) {
            CHECK(offset == seen && seen < total);
            CHECK(size == std::min(Pipe::block, total - seen));
            CHECK(pipe.written() == seen);
            if ((seen / Pipe::block) % 7 == 0) std::this_thread::yield();
            CHECK(std::memcmp(data, expected.data() + seen, size) == 0);
            seen += size;
            return 0;
        });
    });
    o3ds::Collector collector(pipe);
    uint32_t submitted = 0;
    while (submitted < total) {
        state = 1664525u * state + 1013904223u;
        const uint32_t chunk = fragmented ? 1 + state % (2 * Pipe::block + 11) : Pipe::block;
        const uint32_t n = std::min(chunk, total - submitted);
        const auto* data = expected.data() + submitted;
        if (fragmented) {
            CHECK(collector.append(data, n, running));
        } else {
            std::memcpy(pipe.current(), data, n);
            CHECK(pipe.commit(n, running));
        }
        submitted += n;
    }
    CHECK(collector.flush(running));
    CHECK(collector.flush(running)); // flushing an empty collector cannot duplicate the tail
    CHECK(pipe.queued_bytes() == total);
    pipe.finish(true);
    writer.join();
    CHECK(seen == total && pipe.written() == total && pipe.error() == 0);
    CHECK(!pipe.commit(1, running));
    const auto elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    std::printf("%s: %u bytes, %u producer stalls, %.1f MiB/s (host memory only)\n",
                fragmented ? "fragments" : "direct", total, pipe.waits(),
                total / 1048576.0 / std::max(elapsed, 1e-9));
}

static void fill(Pipe& pipe) {
    CHECK(pipe.valid());
    for (uint32_t i = 0; i < Pipe::slots - 1; ++i) {
        pipe.current()[0] = static_cast<uint8_t>(i + 1);
        CHECK(pipe.commit(1, running));
    }
}

static void writer_failure() {
    Pipe pipe;
    fill(pipe);
    std::atomic<bool> blocked{false};
    std::thread writer([&] {
        await(blocked); // trigger the failure only after producer sees a full ring
        pipe.drain([](const uint8_t* data, uint32_t n, uint32_t offset) {
            CHECK(data[0] == 1 && n == 1 && offset == 0);
            return -17;
        });
    });
    pipe.current()[0] = 0xee;
    CHECK(!pipe.commit(1, [&] { blocked.store(true); return false; }));
    pipe.finish(false);
    writer.join();
    CHECK(pipe.waits() == 1 && pipe.error() == -17 && pipe.written() == 0);
    CHECK(pipe.queued_bytes() == Pipe::slots - 1);
}

static void cancel_while_full() {
    Pipe pipe;
    fill(pipe);
    std::atomic<bool> blocked{false}, cancel{false}, release{false};
    uint32_t calls = 0;
    std::thread writer([&] {
        pipe.drain([&](const uint8_t* data, uint32_t n, uint32_t offset) {
            await(blocked);
            cancel.store(true); // a blocked commit must poll cancellation even without write progress
            await(release);
            CHECK(++calls == 1 && data[0] == 1 && n == 1 && offset == 0);
            return 0;
        });
    });
    pipe.current()[0] = 0xee;
    CHECK(!pipe.commit(1, [&] { blocked.store(true); return cancel.load(); }));
    pipe.finish(false);
    release.store(true);
    writer.join();
    CHECK(calls == 1 && pipe.written() == 1 && pipe.error() == 0);
}

static void empty_reader(bool success) {
    Pipe pipe;
    CHECK(pipe.valid());
    CHECK(!pipe.commit(0, running));
    CHECK(!pipe.commit(Pipe::block + 1, running));
    std::atomic<bool> waiting{false}, exited{false};
    std::thread writer([&] {
        waiting.store(true);
        pipe.drain([](auto...) -> int { std::abort(); });
        exited.store(true);
    });
    await(waiting);
    pipe.finish(success);
    await(exited);
    writer.join();
    CHECK(!pipe.written() && !pipe.queued_bytes());
}

int main() {
    stream(false);
    stream(true);
    writer_failure();
    cancel_while_full();
    empty_reader(true);
    empty_reader(false);
    std::puts("Pipe tests passed");
}
