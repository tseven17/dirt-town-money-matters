// The mod's own files, whole, and where they are.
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
// first beside it, then in its place: a crash leaves the old one
inline bool try_to_write(const std::wstring& path, const std::string& text) {
    const std::wstring tmp = path + L".tmp";
    const HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    const bool ok = WriteFile(h, text.data(), (DWORD)text.size(), &put, nullptr) && put == text.size() && FlushFileBuffers(h);
    CloseHandle(h);
    return ok && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
}
// While one of these is there, a file that another program holds for a moment is tried again. All files together have 100 ms: this runs in the game's own loop
inline ULONGLONG g_write_until;
struct Patient { Patient() { g_write_until = GetTickCount64() + 100; } ~Patient() { g_write_until = 0; } };
inline bool write_file(const std::wstring& path, const std::string& text) {
    for (;;) {
        if (try_to_write(path, text)) return true;
        const DWORD error = GetLastError();
        if (GetTickCount64() + 20 >= g_write_until) { SetLastError(error); return false; }
        Sleep(20);
    }
}
inline bool is_missing(const std::wstring& path) {       // false too when nobody can say: then it must not be written over
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    const DWORD e = GetLastError();
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}
inline std::wstring mod_configs() {                      // <game>\mod_configs\, the only folder this mod writes to
    wchar_t p[MAX_PATH + 1];
    DWORD n = GetModuleFileNameW(nullptr, p, MAX_PATH);
    while (n && p[n - 1] != L'\\') n--;
    return std::wstring(p, n) + L"mod_configs\\";
}
inline std::wstring own_file(const wchar_t* name, const std::string& steam_id) {      // of one account on this computer
    return mod_configs() + name + std::to_wstring(strtoull(steam_id.c_str(), nullptr, 10) & 0xFFFFFFFF) + L".txt";
}
}  // namespace mm
