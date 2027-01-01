// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <3ds.h>
#include <cstdlib>
#include <string_view>

namespace o3ds::session {
// This frontend can only be used with developer credentials issued by hShop.
// Never read passwords from another title, the SD card, a URL, or a log.
inline char user[257]{};
inline char secret[257]{};

inline void clear() {
    for (auto data : {user, secret}) {
        volatile char* v = data;
        for (size_t i = 0; i < sizeof(user); ++i) v[i] = 0;
    }
}
inline bool prompt(char (&output)[257], const char* hint, bool hidden) {
    SwkbdState keyboard;
    swkbdInit(&keyboard, SWKBD_TYPE_WESTERN, 2, 256);
    swkbdSetFeatures(&keyboard, 0);
    swkbdSetHintText(&keyboard, hint);
    swkbdSetValidation(&keyboard, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    if (hidden) swkbdSetPasswordMode(&keyboard, SWKBD_PASSWORD_HIDE);
    if (swkbdInputText(&keyboard, output, sizeof output) != SWKBD_BUTTON_CONFIRM) return false;
    // A single printable ASCII header value only.
    for (const unsigned char c : std::string_view(output))
        if (c < 33 || c > 126) return false;
    return *output != 0;
}
inline bool sign_in() {
    if (!prompt(user, "hShop developer API user", false) ||
        !prompt(secret, "hShop developer API password", true) ||
        std::atexit(clear) != 0) {
        clear();
        return false;
    }
    return true;
}

inline bool permitted(std::string_view url) {
    return *user && *secret && (url.starts_with("https://hshop.erista.me/nbapi/") ||
           url.starts_with("https://download2.erista.me/3hs/") ||
           url.starts_with("https://download4.erista.me/nbcontent/"));
}
}
