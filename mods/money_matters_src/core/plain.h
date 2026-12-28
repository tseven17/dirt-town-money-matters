// Numbers as text and back, always with a dot: the scores file, the messages to other players and the game's files need it.
// The C runtime is the one of Windows, shared with the game and its other mods. If one of them picks a language that writes
// 1,5 then snprintf, strtod and sscanf follow it. These do not. build.py checks that nothing here uses the others.
#pragma once
#include <locale.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

namespace mm {
inline _locale_t plain() { static const _locale_t l = _create_locale(LC_ALL, "C"); return l; }
inline void print(char* to, size_t size, _Printf_format_string_ const char* format, ...) {      // cut when it does not fit
    va_list a;
    va_start(a, format);
    _vsnprintf_s_l(to, size, _TRUNCATE, format, plain(), a);
    va_end(a);
}
inline int scan(const char* from, _Scanf_format_string_ const char* format, ...) {
    va_list a;
    va_start(a, format);
    const int n = _vsscanf_l(from, format, plain(), a);
    va_end(a);
    return n;
}
inline double to_double(const char* from, char** end = nullptr) { return _strtod_l(from, end, plain()); }
inline size_t print_date(char* to, size_t size, const char* format, const tm& d) { return _strftime_l(to, size, format, &d, plain()); }
}  // namespace mm
