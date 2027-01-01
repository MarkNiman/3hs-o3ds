// SPDX-License-Identifier: GPL-3.0-or-later
#include "o3ds_range.hh"
#include <cassert>
#include <initializer_list>

int main() {
    using o3ds::resume_matches;
    assert(resume_matches("bytes 1-1/2", 1, 2));
    assert(resume_matches("bytes 131072-262143/262144", 131072, 262144));
    assert(resume_matches("bytes 4294967294-4294967294/4294967295", 4294967294u, UINT32_MAX));
    for (auto v : {"", "bytes ", "bytes 0-9/10", "bytes 1-9/9", "bytes 1-8/10",
                   "bytes 1-9/*", "bytes 1-9/10x", "bytes 1-9/4294967306", "bytes -1-9/10",
                   "bytes 1-9/", "bytes 1-9", "bytes 1-9/10, 1-9/10", "items 1-9/10"})
        assert(!resume_matches(v, 1, 10));
    assert(!resume_matches("bytes 0-1/2", 0, 2));
    assert(!resume_matches("bytes 2-1/2", 2, 2));
}
