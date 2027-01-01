// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "circular_queue.hh"
#include "o3ds_pipe.hh"
#include "sd.hh"

namespace direct {
// Benchmark control. Preserve 3hs 1.6.2's eight-entry CircularQueue and
// malloc/copy/free per block. Use a blocking enqueue when full rather
// than spinning, and always drain ownership on failure or cancellation.
class Legacy {
    struct Block { void* data; uint32_t length, offset; };
    CircularQueue<Block> queue;
    Output& file;
    o3ds::Pipe& storage; // One receive slot is used, as in Sync.
    std::atomic<int32_t> failed{0};
    std::atomic<bool> discarding{false};
    uint32_t submitted = 0;
public:
    std::atomic<uint32_t> bytes{0};
    uint32_t waits = 0;
    Legacy(Output& dest, o3ds::Pipe& pool) : file(dest), storage(pool) {}
    bool valid() const { return storage.valid(); }
    uint8_t* current() const { return storage.current(); }
    uint32_t queued_bytes() const { return submitted; }
    int32_t error() const { return failed.load(); }
    template<class Stop>
    bool commit(uint32_t n, Stop stop) {
        if (stop() || failed.load()) return false;
        void* p = std::malloc(n);
        if (!p) { failed = -2; return false; }
        std::memcpy(p, current(), n);
        Block b{p,n,submitted};
        if (!queue.try_enqueue(b)) {
            ++waits;
            queue.enqueue(b);
        }
        submitted += n;
        return true;
    }
    void finish(bool ok) {
        if (!ok) discarding = true;
        queue.enqueue(Block{});
    }
    void drain() {
        for (;;) {
            auto block = queue.dequeue();
            if (!block.data) return;
            if (!discarding.load() && !failed.load()) {
                auto rc = file.write(block.data, block.length, block.offset);
                if (rc) failed = rc;
                else bytes = block.offset + block.length;
            }
            std::free(block.data);
        }
    }
};
}
