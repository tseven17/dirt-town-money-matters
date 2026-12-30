@echo off
rem Builds money_matters.dll (public game) and money_matters_staging5.dll (beta branch) and puts the finished mod in build\money_matters. Needs Visual Studio 2022 or newer with "Desktop development with C++".
setlocal
set "ROOT=%~dp0"
set "SRC=%ROOT%mods\money_matters_src"
set "TYPES=%ROOT%mods\vehicle_search_src\core"
set "LOADER=%ROOT%vendor\DirtTownModLoader"
set "IM=%LOADER%\third_party\imgui-1.92.9-docking"
set "OUT=%ROOT%build\money_matters"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo Visual Studio with the C++ tools was not found.& exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist "%ROOT%build\obj" mkdir "%ROOT%build\obj"
if not exist "%OUT%" mkdir "%OUT%"
cd /d "%ROOT%build\obj"
rc /nologo /fo version.res "%SRC%\mod\version.rc" || exit /b 1
rem Brepro, deterministic, pathmap: the same source gives the same file. EHa: a fault in the mod lets go of its locks and is caught.
rem Gw, OPT:REF, OPT:ICF: code and data nothing uses is left out, functions that are the same are kept once.
rem guard:cf: Windows checks each jump through a pointer. MT without libucrt.lib, with ucrt.lib: the C++ runtime is in the DLL, the C runtime is the one of Windows 10 and 11, which the game uses too.
cl /nologo /Brepro /experimental:deterministic /pathmap:"%ROOT:~0,-1%"=src /O2 /Gw /MT /guard:cf /EHa /std:c++20 /utf-8 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /W3 /DNDEBUG /I "%SRC%\core" /I "%SRC%\game" /I "%TYPES%" /I "%ROOT%mods\shared\t7_keys" /I "%LOADER%\sdk" /I "%IM%" /DIMGUI_USER_CONFIG="\"imgui_parts.h\"" "%SRC%\game\*.cpp" "%SRC%\core\*.cpp" "%TYPES%\types.cpp" "%IM%\imgui.cpp" "%IM%\imgui_draw.cpp" "%IM%\imgui_tables.cpp" "%IM%\imgui_widgets.cpp" version.res /LD /Fe:"%OUT%\money_matters.dll" /link /Brepro /guard:cf /OPT:REF /OPT:ICF /NODEFAULTLIB:libucrt.lib ucrt.lib user32.lib || exit /b 1
rem the same source for the beta branch staging5
rc /nologo /d T7_STAGING5 /fo version.res "%SRC%\mod\version.rc" || exit /b 1
cl /nologo /DT7_STAGING5 /Brepro /experimental:deterministic /pathmap:"%ROOT:~0,-1%"=src /O2 /Gw /MT /guard:cf /EHa /std:c++20 /utf-8 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /W3 /DNDEBUG /I "%SRC%\core" /I "%SRC%\game" /I "%TYPES%" /I "%ROOT%mods\shared\t7_keys" /I "%LOADER%\sdk" /I "%IM%" /DIMGUI_USER_CONFIG="\"imgui_parts.h\"" "%SRC%\game\*.cpp" "%SRC%\core\*.cpp" "%TYPES%\types.cpp" "%IM%\imgui.cpp" "%IM%\imgui_draw.cpp" "%IM%\imgui_tables.cpp" "%IM%\imgui_widgets.cpp" version.res /LD /Fe:"%OUT%\money_matters_staging5.dll" /link /Brepro /guard:cf /OPT:REF /OPT:ICF /NODEFAULTLIB:libucrt.lib ucrt.lib user32.lib || exit /b 1
del /q "%OUT%\*.lib" "%OUT%\*.exp" 2>nul
copy /y "%SRC%\mod\mod.toml" "%OUT%" >nul
copy /y "%SRC%\mod\README.txt" "%OUT%" >nul
if not exist "%OUT%\docs" mkdir "%OUT%\docs"
copy /y "%SRC%\mod\THIRD_PARTY.txt" "%OUT%\docs" >nul
echo Built "%OUT%"
echo SHA-256 of the DLL, to compare with the one in README.md:
certutil -hashfile "%OUT%\money_matters.dll" SHA256 | findstr /v ":"
certutil -hashfile "%OUT%\money_matters_staging5.dll" SHA256 | findstr /v ":"
