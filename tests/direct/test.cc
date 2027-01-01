// SPDX-License-Identifier: GPL-3.0-only
#define main console_main
#include "../../direct/main.cc"
#undef main

std::vector<u8> payload(13*o3ds::Pipe::block+971);
int requests;

namespace direct {
bool net_init() { return true; }
void net_exit() {}
bool scan_url(std::string& url) { url="https://example.org/test.zip"; return true; }
bool fetch(const std::string&, Target& target, std::string&) {
    ++requests;
    assert(!mock::home && !mock::sleep_ok);
    if (!target.begin(payload.size()+(mock::fault==mock::Truncate))) return false;
    for (size_t i=0; i<payload.size(); i+=13007) {
        if (i>payload.size()/2 && mock::fault==mock::Network) return false;
        if (!target.progress() || !target.write(payload.data()+i,
                std::min<size_t>(13007,payload.size()-i))) return false;
    }
    return true;
}
}

void check(bool keep) {
    assert(mock::home && mock::sleep_ok && mock::opened.empty());
    assert(!mock::threads && !mock::archives);
    assert(mock::files.size()==size_t(keep));
    if (keep) {
        auto& [name,data]=*mock::files.begin();
        assert(name.ends_with(".zip") && data==payload);
        mock::files.clear();
    }
}

int main() {
    using namespace mock;
    for (size_t i=0; i<payload.size(); ++i) payload[i]=u8(i%251);
    for (auto m : {SyncMode,LegacyMode,PipeMode}) {
        for (auto f : {None,Network,Short,Write,Flush,Rename,NoSpace,Cancel,ThreadFail,Truncate}) {
            if (f==ThreadFail && m==SyncMode) continue;
            fault=f;
            Report report{};
            bool ok=Transfer(m).run("https://example.org/test.zip","zip",true,report);
            assert(ok==(f==None));
            assert(report.bytes==(ok ? payload.size() : 0));
            check(ok);
        }
    }
    fault=None;
    requests=0;
    keys={KEY_Y,KEY_A,KEY_B,KEY_A,KEY_A,KEY_B,KEY_START};
    assert(console_main()==0 && keys.empty() && requests==4);
    check(true);
    std::fprintf(stderr,"OK: Sync/Legacy/Pipe, file bytes, failures, cleanup, benchmark + QR menu\n");
}
