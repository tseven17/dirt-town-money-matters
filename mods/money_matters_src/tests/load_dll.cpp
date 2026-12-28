// Loads the finished DLL the way the mod loader does, in a program that is not the game: everything it imports must be
// there, and without the loader it must do nothing. Usage: load_dll.exe <money_matters.dll>
#include <windows.h>
#include <cstdio>
int main(int, char** argv) {
    const HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("FAIL: the DLL does not load, error %lu\n", GetLastError()); return 1; }
    if (!FreeLibrary(h) || GetModuleHandleA("money_matters.dll")) { puts("FAIL: the DLL does not unload"); return 1; }
    puts("the DLL loads and unloads");
}
