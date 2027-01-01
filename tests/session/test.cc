// SPDX-License-Identifier: GPL-3.0-or-later
#include "o3ds_session.hh"
int main() {
    using namespace o3ds::session;
    constexpr auto api = "https://hshop.erista.me/nbapi/index";
    assert(!permitted(api));
    assert(sign_in() && permitted(api));
    assert(permitted("https://download2.erista.me/3hs/version"));
    assert(permitted("https://download4.erista.me/nbcontent/1/request"));
    for (auto url : {"https://example.org/", "http://hshop.erista.me/nbapi/index",
         "https://hshop.erista.me.example.org/nbapi/", "https://hshop.erista.me@other.test/nbapi/",
         "https://hshop.erista.me/nbapi2/index", "https://download2.erista.me/public/"})
        assert(!permitted(url));
    clear();
    for (auto input : {"", "a\nb", "a\rb", "a b", static_cast<const char*>(nullptr)}) {
        question = 0;
        response[1] = input;
        assert(!sign_in() && !permitted(api));
        for (char c : user) assert(c == 0);
        for (char c : secret) assert(c == 0);
    }
}
