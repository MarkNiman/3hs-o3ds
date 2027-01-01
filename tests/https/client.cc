// SPDX-License-Identifier: GPL-3.0-only
#include "net.hh"

#include <cstdio>
#include <cstdlib>

#define CHECK(expr) do { if (!(expr)) { \
    std::fprintf(stderr, "client.cc:%d: %s\n", __LINE__, #expr); \
    std::exit(1); \
} } while (0)

namespace {
constexpr size_t payload = 131073;
struct Sink final : direct::Target {
    std::string scenario;
    size_t bytes = 0;
    uint64_t expected = 0;
    unsigned started = 0;

    explicit Sink(const std::string& name) : scenario(name) {}
    bool begin(uint64_t n) override {
        CHECK(++started == 1);
        expected = n;
        return scenario != "reject";
    }
    bool write(const unsigned char* data, size_t n) override {
        CHECK(started == 1);
        CHECK(bytes + n <= payload);
        for (size_t i = 0; i < n; ++i)
            CHECK(data[i] == ((bytes + i) % 251));
        bytes += n;
        return scenario != "fail";
    }
    bool progress() override { return scenario != "cancel"; }
};

void run(const std::string& url, const std::string& scenario, bool success) {
    std::printf("HTTPS fixture: %s\n", scenario.c_str());
    std::fflush(stdout);
    Sink sink(scenario);
    std::string error = "stale error";
    const bool ok = direct::fetch(url, sink, error);
    CHECK(ok == success);
    CHECK(ok == error.empty());
    CHECK(error.find("private-marker") == std::string::npos);
    if (success) {
        CHECK(sink.started == 1);
        CHECK(sink.expected == ((scenario == "chunked" || scenario == "empty") ? 0 : payload));
        CHECK(sink.bytes == (scenario == "empty" ? 0 : payload));
    } else if (scenario == "partial" || scenario == "fail") {
        CHECK(sink.started == 1 && sink.bytes > 0);
    } else if (scenario == "reject") {
        CHECK(sink.started == 1 && sink.bytes == 0);
    } else {
        CHECK(sink.started == 0 && sink.bytes == 0);
    }
}
}

int main(int argc, char** argv) {
    CHECK(argc == 4);
    const std::string base = std::string("https://127.0.0.1:") + argv[1] + "/";
    run(base, "before-init", false);
    CHECK(direct::net_init());
    for (const std::string scenario : {"ok", "redirect", "chunked", "empty"})
        run(base + scenario, scenario, true);
    for (const std::string scenario : {"missing", "partial", "loop", "drop", "cancel",
                                       "reject", "fail", "no-content", "unexpected-range", "webpage"})
        run(base + scenario + "?private-marker", scenario, false);
    run("http://127.0.0.1/", "plain-http", false);
    run(std::string("https://127.0.0.1:") + argv[2] + "/ok", "untrusted", false);
    run(std::string("https://127.0.0.1:") + argv[3] + "/ok", "wrong-host", false);
    direct::net_exit();
    run(base, "after-exit", false);
    std::puts("HTTPS tests passed");
}
