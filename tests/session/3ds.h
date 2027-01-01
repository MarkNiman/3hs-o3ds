// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cassert>
#include <cstddef>
#include <cstring>
struct SwkbdState { bool hidden{}; };
enum { SWKBD_TYPE_WESTERN, SWKBD_NOTEMPTY_NOTBLANK, SWKBD_PASSWORD_HIDE, SWKBD_BUTTON_CONFIRM };
inline const char *response[] = {"demo", "test-only"};
inline int question;
inline void swkbdInit(SwkbdState*,int,int,int) {}
inline void swkbdSetFeatures(SwkbdState*,int) {}
inline void swkbdSetValidation(SwkbdState*,int,int,int) {}
inline void swkbdSetHintText(SwkbdState*,const char*) {}
inline void swkbdSetPasswordMode(SwkbdState* s,int m) { s->hidden = m == SWKBD_PASSWORD_HIDE; }
inline int swkbdInputText(SwkbdState* s,char* dest,size_t len) {
    assert(question < 2 && s->hidden == (question == 1));
    auto text = response[question++];
    if (!text) return -1;
    assert(std::strlen(text)<len);
    std::strcpy(dest,text);
    return SWKBD_BUTTON_CONFIRM;
}
