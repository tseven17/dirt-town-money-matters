"""Build and test Money Matters (loader DLL mod). Run: python -I mods/money_matters_src/build.py [test] [pictures=<folder>]
With pictures the panel's pages are drawn outside the game into that folder. Older releases' zips stay.
Objects and the test exe go to a temp dir. Needs MSVC and the installed game (read only, for the tests)."""
import pathlib, re, shutil, subprocess, sys, tempfile, zipfile
SRC = pathlib.Path(__file__).resolve().parent
OUT = SRC.parent / "money_matters"
TYPES = SRC.parent / "vehicle_search_src/core"            # its rules for what type a machine is
LOADER = SRC.parents[1] / "vendor/DirtTownModLoader"
VC = r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
EXE = r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town\dirttown.exe"
IM = LOADER / "third_party/imgui-1.92.9-docking"
version = re.search(r'^version = "(.+)"', (SRC / "mod/mod.toml").read_text(), re.M)[1]
rc, comma = (SRC / "mod/version.rc").read_text(), ",".join((version + ".0.0").split(".")[:4])
if rc.count(f'"{version}"') != 2 or rc.count(comma) != 2: sys.exit("mod/version.rc has another version than mod.toml")
SHOTS = next((pathlib.Path(a[9:]).resolve() for a in sys.argv if a.startswith("pictures=")), None)
for f in [*SRC.glob("core/*"), *SRC.glob("game/*")]:     # see core/plain.h
    if f.name != "plain.h" and (bad := re.search(r"\b(s?n?printf|strto[df]|ato[fF]|sto[df]|sscanf|strftime|\w*stream)\b *[(>]", f.read_text())): sys.exit(f"{f.name}: use core/plain.h, not {bad[1]}")
with tempfile.TemporaryDirectory() as t:
    cl = f'cl /nologo /O2 /Gw /MT /EHa /std:c++20 /utf-8 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /W3 /I "{SRC}\\core" /I "{SRC}\\game" /I "{TYPES}"'
    core = " ".join(f'"{SRC}\\core\\{f}.cpp"' for f in ("scores", "activity", "awards", "machine_types", "jobs", "desk")) + f' "{TYPES}\\types.cpp"'
    ui = f'/I "{LOADER}\\sdk" /I "{IM}" /DIMGUI_USER_CONFIG="\\"imgui_parts.h\\""'
    im = " ".join(f'"{IM}\\{f}.cpp"' for f in ("imgui", "imgui_draw", "imgui_tables", "imgui_widgets"))
    dll = f'rc /nologo /fo version.res "{SRC}\\mod\\version.rc" || exit /b 1\n{cl} /Brepro /experimental:deterministic /pathmap:"{t}"=src\\build\\obj /pathmap:"{SRC.parents[1]}"=src /DNDEBUG {ui} "{SRC}\\game\\*.cpp" "{SRC}\\core\\*.cpp" "{TYPES}\\types.cpp" {im} version.res /LD /Fe:money_matters.dll /link /Brepro /OPT:REF /OPT:ICF /NODEFAULTLIB:libucrt.lib ucrt.lib user32.lib || exit /b 1\n'        # as in build.bat, which says what they are for: both must give the same file
    shots = f'"{SHOTS}"' if SHOTS else ""
    if SHOTS: SHOTS.mkdir(parents=True, exist_ok=True)
    pages = (f'mkdir ui\n{cl.replace("/DIMGUI_DISABLE_DEBUG_TOOLS", "")} /Foui\\ {ui} "{SRC}\\tests\\ui_test.cpp" {core} "{SRC}\\core\\upgrade_rules.cpp" {im} /Fe:ui.exe /link user32.lib || exit /b 1\n.\\ui.exe {shots} || exit /b 1\n')
    load = f'{cl} "{SRC}\\tests\\load_dll.cpp" /Fe:load_dll.exe || exit /b 1\n.\\load_dll.exe money_matters.dll || exit /b 1\n'
    bat = pathlib.Path(t, "b.bat")
    bat.write_text(f'@echo off\ncall "{VC}" >nul 2>nul\ncd /d "{t}"\n'
                   f'{cl} "{SRC}\\tests\\tests.cpp" {core} /Fe:tests.exe || exit /b 1\n'
                   f'.\\tests.exe "{EXE}" || exit /b 1\n'
                   f'{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\spill_sim.cpp" {core} /Fe:sim.exe || exit /b 1\n'
                   f'.\\sim.exe || exit /b 1\n'
                   f'mkdir ups\n{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\upgrade_sim.cpp" "{SRC}\\game\\upgrades.cpp" "{SRC}\\core\\upgrade_rules.cpp" /Fe:ups\\ups.exe /link user32.lib || exit /b 1\n'
                   f'"%CD%\\ups\\ups.exe" || exit /b 1\n'
                   f'{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\respawn_sim.cpp" "{SRC}\\game\\respawn.cpp" /Fe:respawn.exe || exit /b 1\n.\\respawn.exe || exit /b 1\n'
                   f'{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\pay_sim.cpp" "{SRC}\\game\\pay.cpp" /Fe:pay.exe || exit /b 1\n.\\pay.exe || exit /b 1\n'
                   f'{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\work_sim.cpp" "{SRC}\\game\\work.cpp" {core} /Fe:work.exe || exit /b 1\n.\\work.exe || exit /b 1\n' + pages + ("" if "test" in sys.argv else dll + load))
    if subprocess.run(["cmd", "/c", str(bat)]).returncode: sys.exit("build failed")
    if "test" in sys.argv: sys.exit()
    shutil.rmtree(OUT, ignore_errors=True)
    (OUT / "docs").mkdir(parents=True)
    shutil.copy2(pathlib.Path(t, "money_matters.dll"), OUT)
    for f in ("mod.toml", "README.txt"): shutil.copy2(SRC / "mod" / f, OUT)
    shutil.copy2(SRC / "mod/THIRD_PARTY.txt", OUT / "docs")          # the loader takes files elsewhere for replacements of the game's
ZIP = OUT.parent / f"money_matters_{version}.zip"        # the release: unpack into <game>/mods
with zipfile.ZipFile(ZIP, "w", zipfile.ZIP_DEFLATED) as z:
    for f in sorted(OUT.rglob("*")):
        if f.is_file(): z.write(f, f"{OUT.name}/{f.relative_to(OUT).as_posix()}")
print("built", OUT, ZIP)
