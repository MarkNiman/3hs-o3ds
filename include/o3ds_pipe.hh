// 3hs O3DS fork, 2027. GPL-3.0-or-later.
// One producer, one writer. A full slot belongs to the reader until its write returns.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#ifdef __3DS__
#include <3ds.h>
#else
#include <mutex>
#include <condition_variable>
#include <chrono>
#endif

namespace o3ds {
class Wake {
#ifdef __3DS__
    LightEvent event;
public:
    Wake() { LightEvent_Init(&event, RESET_ONESHOT); }
    void post() { LightEvent_Signal(&event); }
    void wait() { LightEvent_WaitTimeout(&event, 50'000'000); }
#else
    std::mutex lock;
    std::condition_variable condition;
    bool ready = false;
public:
    void post() { std::lock_guard<std::mutex> g(lock); ready = true; condition.notify_one(); }
    void wait() {
        std::unique_lock<std::mutex> g(lock);
        condition.wait_for(g, std::chrono::milliseconds(50), [&]{ return ready; });
        ready = false;
    }
#endif
};

class Pipe {
public:
    static constexpr uint32_t block = 128u * 1024;
    static constexpr uint32_t slots = 4;
    static constexpr uint32_t capacity = slots * block;
private:
    struct Entry { uint32_t size, offset; };
    Entry entries[slots]{};
    uint8_t* const storage = static_cast<uint8_t*>(std::malloc(capacity));
    // Indices are monotonically increasing unsigned counters. One slot is reserved for RX.
    std::atomic<uint32_t> produced{0}, consumed{0}, persisted{0};
    std::atomic<int32_t> failure{0};
    std::atomic<bool> finished{false}, cancelled{false};
    Wake readable, writable;
    uint32_t submitted = 0;
    uint32_t stalls = 0;
public:
    Pipe() = default;
    ~Pipe() { std::free(storage); } // join the writer before releasing the pipe
    Pipe(const Pipe&) = delete;
    Pipe& operator=(const Pipe&) = delete;
    bool valid() const { return storage != nullptr; }
    uint8_t* current() const {
        return storage ? storage + (produced.load(std::memory_order_relaxed) % slots) * block : nullptr;
    }
    uint32_t queued_bytes() const { return submitted; } // producer or after join only
    uint32_t waits() const { return stalls; }
    uint32_t written() const { return persisted.load(); }
    int32_t error() const { return failure.load(); }

    template<class Cancel>
    bool commit(uint32_t n, Cancel stop) {
        if (!storage || !n || n > block || n > UINT32_MAX - submitted || finished.load()) return false;
        const uint32_t head = produced.load(std::memory_order_relaxed);
        if (head - consumed.load() >= slots - 1) ++stalls;
        while (head - consumed.load() >= slots - 1) {
            if (failure.load() || stop()) return false;
            writable.wait();
        }
        if (failure.load() || stop()) return false;
        entries[head % slots] = {n, submitted};
        submitted += n;
        produced.store(head + 1);
        readable.post();
        return true;
    }

    // Only the producer calls finish. A failed download discards still-pending slots.
    void finish(bool success) {
        if (!success) cancelled.store(true);
        finished.store(true);
        readable.post();
    }

    template<class Write>
    void drain(Write write) {
        for (;;) {
            const uint32_t tail = consumed.load(std::memory_order_relaxed);
            const bool end = finished.load();
            if (cancelled.load()) return;
            if (tail == produced.load()) {
                if (end) return;
                readable.wait();
                continue;
            }
            const auto entry = entries[tail % slots];
            const int32_t rc = write(storage + (tail % slots) * block, entry.size, entry.offset);
            if (rc != 0) {
                failure.store(rc);
                writable.post();
                return;
            }
            persisted.store(entry.offset + entry.size);
            consumed.store(tail + 1);
            writable.post();
        }
    }
};

// For backends that supply short, borrowed buffers (e.g. libcurl).
template<class Sink = Pipe>
class Collector {
    Sink& pipe;
    uint32_t fill = 0;
public:
    explicit Collector(Sink& p) : pipe(p) {}
    template<class Cancel>
    bool append(const uint8_t* src, size_t size, Cancel stop) {
        if (!pipe.valid() || pipe.error() || size > UINT32_MAX - pipe.queued_bytes() - fill) return false;
        while (size) {
            const size_t n = size < Pipe::block - fill ? size : Pipe::block - fill;
            std::memcpy(pipe.current() + fill, src, n);
            fill += n;
            src += n;
            size -= n;
            if (fill == Pipe::block && !flush(stop)) return false;
        }
        return true;
    }
    template<class Cancel>
    bool flush(Cancel stop) {
        if (fill && !pipe.commit(fill, stop)) return false;
        fill = 0;
        return !pipe.error();
    }
};
}
