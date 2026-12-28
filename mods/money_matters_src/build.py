"""Build and test Money Matters (loader DLL mod). Run: python -I mods/money_matters_src/build.py [test]
Objects and the test exe go to a temp dir. Needs MSVC and the installed game (read only, for the tests)."""
import os, pathlib, re, shutil, subprocess, sys, tempfile, zipfile
SRC = pathlib.Path(__file__).resolve().parent
OUT = SRC.parent / "money_matters"
TYPES = SRC.parent / "vehicle_search_src/core"            # its rules for what type a machine is
LOADER = SRC.parents[1] / "vendor/DirtTownModLoader"
VC = r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
EXE = r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town\dirttown.exe"
LOG = next(iter(sorted(pathlib.Path(os.environ["APPDATA"], "Dirt Town").glob("*/player/logbook.toml"))), "")
LOGS = f'"{LOG.parents[1] / "log"}"' if LOG else ""
IM = LOADER / "third_party/imgui-1.92.9-docking"
version = re.search(r'^version = "(.+)"', (SRC / "mod/mod.toml").read_text(), re.M)[1]
if (SRC / "mod/version.rc").read_text().count(f'"{version}"') != 2: sys.exit("mod/version.rc has another version than mod.toml")
with tempfile.TemporaryDirectory() as t:
    cl = f'cl /nologo /O2 /MT /EHa /std:c++20 /utf-8 /DNOMINMAX /W3 /I "{SRC}\\core" /I "{SRC}\\game" /I "{TYPES}"'
    core = " ".join(f'"{SRC}\\core\\{f}.cpp"' for f in ("scores", "activity", "awards", "machine_types")) + f' "{TYPES}\\types.cpp"'
    ui = f'/I "{LOADER}\\sdk" /I "{IM}" /DIMGUI_USER_CONFIG="\\"../../sdk/imconfig_game.h\\""'
    im = " ".join(f'"{IM}\\{f}.cpp"' for f in ("imgui", "imgui_draw", "imgui_tables", "imgui_widgets"))
    dll = f'rc /nologo /fo version.res "{SRC}\\mod\\version.rc" || exit /b 1\n{cl} /Brepro /DNDEBUG {ui} "{SRC}\\game\\*.cpp" "{SRC}\\core\\*.cpp" "{TYPES}\\types.cpp" {im} version.res /LD /Fe:money_matters.dll /link /Brepro user32.lib || exit /b 1\n'        # Brepro: no time of day in it, so the same source gives the same file
    bat = pathlib.Path(t, "b.bat")
    bat.write_text(f'@echo off\ncall "{VC}" >nul 2>nul\ncd /d "{t}"\n'
                   f'{cl} "{SRC}\\tests\\tests.cpp" {core} /Fe:tests.exe || exit /b 1\n'
                   f'.\\tests.exe "{EXE}" "{LOG}" {LOGS} || exit /b 1\n'
                   f'{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\spill_sim.cpp" {core} /Fe:sim.exe || exit /b 1\n'
                   f'.\\sim.exe || exit /b 1\n'
                   f'mkdir ups\n{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\upgrade_sim.cpp" "{SRC}\\game\\upgrades.cpp" "{SRC}\\core\\upgrade_rules.cpp" /Fe:ups\\ups.exe /link user32.lib || exit /b 1\n'
                   f'"%CD%\\ups\\ups.exe" || exit /b 1\n'
                   f'{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\respawn_sim.cpp" "{SRC}\\game\\respawn.cpp" /Fe:respawn.exe || exit /b 1\n.\\respawn.exe || exit /b 1\n'
                   f'{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\pay_sim.cpp" "{SRC}\\game\\pay.cpp" /Fe:pay.exe || exit /b 1\n.\\pay.exe || exit /b 1\n' + ("" if "test" in sys.argv else dll))
    if subprocess.run(["cmd", "/c", str(bat)]).returncode: sys.exit("build failed")
    if "test" in sys.argv: sys.exit()
    shutil.rmtree(OUT, ignore_errors=True)
    (OUT / "docs").mkdir(parents=True)
    shutil.copy2(pathlib.Path(t, "money_matters.dll"), OUT)
    for f in ("mod.toml", "README.txt"): shutil.copy2(SRC / "mod" / f, OUT)
    shutil.copy2(SRC / "mod/THIRD_PARTY.txt", OUT / "docs")          # the loader takes files elsewhere for replacements of the game's
for old in OUT.parent.glob("money_matters_*.zip"): old.unlink()
ZIP = OUT.parent / f"money_matters_{version}.zip"        # the release: unpack into <game>/mods
with zipfile.ZipFile(ZIP, "w", zipfile.ZIP_DEFLATED) as z:
    for f in sorted(OUT.rglob("*")):
        if f.is_file(): z.write(f, f"{OUT.name}/{f.relative_to(OUT).as_posix()}")
print("built", OUT, ZIP)
