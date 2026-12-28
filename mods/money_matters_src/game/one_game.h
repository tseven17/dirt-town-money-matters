// The scores file belongs to one running game: a second one would write its own older copy over it.
#pragma once
#include <windows.h>
#include <string>

namespace mm {
// false: another game has it. Windows lets go of it however this game ends, and the file goes with it
inline bool hold_alone(const std::wstring& path, HANDLE& h) {
    if (h) return true;
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (f == INVALID_HANDLE_VALUE) return GetLastError() != ERROR_SHARING_VIOLATION;       // any other trouble is none of this one's
    h = f;
    return true;
}
}  // namespace mm
