// The texts in other languages (mods/shared/t7_lang.h), without the parts of windows.h whose macros take plain names like "small" and "far".
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../shared/t7_lang.h"
#include "plain.h"
#include <string>
namespace mm {
inline const char* colon() { return t7lang::g_code[0] == 'f' && t7lang::g_code[1] == 'r' ? " : " : ": "; }      // French has a space before it
inline std::string form(_Printf_format_string_ const char* format, ...) {      // a sentence of any length, in any language
    va_list a, b;
    va_start(a, format); va_copy(b, a);
    const int n = _vscprintf_l(format, plain(), a);
    std::string s(n > 0 ? (size_t)n + 1 : 1, '\0');
    if (n > 0) _vsnprintf_s_l(s.data(), s.size(), _TRUNCATE, format, plain(), b);
    va_end(b); va_end(a);
    s.pop_back();
    return s;
}
}  // namespace mm
#undef near
#undef far
#undef NEAR
#undef FAR
#define NEAR
#define FAR
