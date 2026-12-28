// Reads a whole file.
#pragma once
#include <windows.h>
#include <string>

namespace mm {
// false: it is not there, held by another program or could not be read to its end. GetLastError says why
inline bool read_file(const std::wstring& path, std::string& out) {
    out.clear();
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size = {};
    if (GetFileSizeEx(f, &size) && size.QuadPart > 0 && size.QuadPart < 1 << 30) out.reserve((size_t)size.QuadPart);
    std::string part(64 * 1024, 0);
    DWORD n = 0, error = 0;
    do {
        if (!ReadFile(f, part.data(), (DWORD)part.size(), &n, nullptr)) { error = GetLastError(); break; }
        out.append(part.data(), n);
    } while (n);
    CloseHandle(f);
    SetLastError(error);
    return !error;
}
}  // namespace mm
