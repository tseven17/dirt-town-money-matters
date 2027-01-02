"""Build and test Money Matters (loader DLL mod). Run: python -I mods/money_matters_src/build.py [test | pair | power | ui] [pictures=<folder>] [fonts=<folder>]
With pictures the panel's pages are drawn outside the game into that folder. Older releases' zips stay.
fonts: the game's own fonts for the tests in each language; without it they are taken out of the installed game.
Objects and the test exe go to a temp dir. Needs MSVC and the two builds of the game in reference/builds (read only, for the tests)."""
import pathlib, re, shutil, subprocess, sys, tempfile, zipfile
SRC = pathlib.Path(__file__).resolve().parent
OUT = SRC.parent / "money_matters"
TYPES = SRC.parent / "vehicle_search_src/core"            # Vehicle Search, for the test of both mods together
KEYS = SRC.parent / "shared/t7_keys"
LOADER = SRC.parents[1] / "vendor/DirtTownModLoader"
VC = r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
# Built twice: for the public game and for the beta branch staging5 (mods/shared/t7_keys/builds.h). (what comes after the name of the DLL, the switch, the exe for the tests)
EXES = SRC.parents[1] / "reference/builds"
BUILDS = [("", "", EXES / "8bc760ee0dcf/dirttown.exe"), ("_staging5", " /DT7_STAGING5", EXES / "d92831bb5c11/dirttown.exe")]
IM = LOADER / "third_party/imgui-1.92.9-docking"
version = re.search(r'^version = "(.+)"', (SRC / "mod/mod.toml").read_text(), re.M)[1]
rc, comma = (SRC / "mod/version.rc").read_text(), ",".join((version + ".0.0").split(".")[:4])
if rc.count(f'"{version}"') != 2 or rc.count(comma) != 2: sys.exit("mod/version.rc has another version than mod.toml")
FONTS = next((pathlib.Path(a[6:]).resolve().as_posix() for a in sys.argv[1:] if a.startswith("fonts=")), "")
LANGS = sorted(f.stem for f in (SRC / "lang").glob("*.toml"))
if subprocess.run([sys.executable, "-I", str(SRC.parents[1] / "tools/t7_lang.py"), "check", "money_matters", "t7_window"]).returncode: sys.exit("the translations are not ready: tools/t7_lang.py")
WORDS = "t7_words.h"                                      # made by that tool: the other languages. The looks at the English below are not for it
SHOTS = next((pathlib.Path(a[9:]).resolve() for a in sys.argv if a.startswith("pictures=")), None)
for f in [*SRC.glob("core/*"), *SRC.glob("game/*")]:     # see core/plain.h
    if f.name not in ("plain.h", WORDS) and (bad := re.search(r"\b(s?n?printf|strto[df]|ato[fF]|sto[df]|sscanf|strftime|\w*stream)\b *[(>]", f.read_text(encoding="utf-8"))): sys.exit(f"{f.name}: use core/plain.h, not {bad[1]}")
# What players read is in American English and plain letters (no long dashes): the texts, and every string in the code (comments and names in the code are free)
BRITISH = r"(?i)favourit|colour|labour|grey|honour|neighbour|harbour|behaviour|armour|licence|defence|metres?\b|litres?\b|centre|tyre|catalogue|programme\b|cancell(?!ation)|travell|labell|(?:real|organ|recogn|custom|optim|minim|maxim|priorit|summar)is(?:e|ing)|[^\x00-\x7e\u2714]"         # and the check mark of the page
STRINGS = r"""//.*|'(?:\\.|[^'\\\n])+'|"((?:\\.|[^"\\\n])*)\""""
def shown(f):
    t = f.read_text(encoding="utf-8")
    return t if f.suffix in (".txt", ".toml") else "\n".join(m[1] or "" for m in re.finditer(STRINGS, t))
if bad := [f"{f.name}: {w}" for f in [SRC / "NEXUS_PAGE.txt", *SRC.glob("mod/*.t*"), *SRC.glob("core/*"), *SRC.glob("game/*")] if f.name != WORDS for w in re.findall(BRITISH, shown(f))]: sys.exit("not American English: " + ", ".join(bad))
def make(t, end, flag, exe):
    """Tests and builds the DLL for one game build in the folder t."""
    cl = f'cl /nologo /O2 /Gw /MT /guard:cf /EHa /std:c++20 /utf-8 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /D_USE_STD_VECTOR_ALGORITHMS=0{flag} /W3 /I "{SRC}\\core" /I "{SRC}\\game" /I "{KEYS}"'
    core = " ".join(f'"{SRC}\\core\\{f}.cpp"' for f in ("scores", "activity", "awards", "machine_types", "upgrade_rules"))
    ui = f'/I "{LOADER}\\sdk" /I "{IM}" /DIMGUI_USER_CONFIG="\\"imgui_parts.h\\""'
    im = " ".join(f'"{IM}\\{f}.cpp"' for f in ("imgui", "imgui_draw", "imgui_tables", "imgui_widgets"))
    dll = f'rc /nologo{flag.replace("/D", "/d ")} /fo version.res "{SRC}\\mod\\version.rc" || exit /b 1\n{cl} /Brepro /experimental:deterministic /pathmap:"{t}"=src\\build\\obj /pathmap:"{SRC.parents[1]}"=src /DNDEBUG {ui} "{SRC}\\game\\*.cpp" "{SRC}\\core\\*.cpp" {im} version.res /LD /Fe:money_matters{end}.dll /link /Brepro /guard:cf /OPT:REF /OPT:ICF /NODEFAULTLIB:libucrt.lib ucrt.lib user32.lib || exit /b 1\n'        # as in the public repo's build.bat, which says what they are for: both must give the same file
    shots = f'"{SHOTS}"' if SHOTS else ""
    if SHOTS: SHOTS.mkdir(parents=True, exist_ok=True)
    # The test of the panel notes every text that is drawn (tests/words.h): one line more in its own copy of imgui_draw.cpp
    top, draw = "const char* text_begin, const char* text_end, float wrap_width, const ImVec4* cpu_fine_clip_rect)\n{\n", (IM / "imgui_draw.cpp").read_text(encoding="utf-8")
    if draw.count(top) != 1: sys.exit("ImDrawList::AddText looks different: tests/words.h cannot note the texts")
    pathlib.Path(t, "noted_draw.cpp").write_text(draw.replace('#include "imgui_internal.h"\n', '#include "imgui_internal.h"\n#include "words.h"\n', 1).replace(top, top + "    words::Note note(this, font, font_size, pos, col, text_begin, text_end, wrap_width, cpu_fine_clip_rect);\n"), encoding="utf-8")
    note = pathlib.Path(t, "noted_draw.cpp").read_text(encoding="utf-8")
    for rect in ("AddRect(const ImVec2& p_min, const ImVec2& p_max, ImU32 col, float rounding, float thickness, ImDrawFlags flags)\n{\n", "AddRectFilled(const ImVec2& p_min, const ImVec2& p_max, ImU32 col, float rounding, ImDrawFlags flags)\n{\n"):
        at = "void ImDrawList::" + rect
        if note.count(at) != 1: sys.exit("ImDrawList::AddRect looks different: tests/words.h cannot note the boxes")
        note = note.replace(at, at + "    words::box(this, p_min, p_max);\n")
    pathlib.Path(t, "noted_draw.cpp").write_text(note, encoding="utf-8")
    noted = im.replace(f'"{IM}\\imgui_draw.cpp"', f'/DFONTS="\\"{FONTS}\\"" /I "{SRC}\\tests" noted_draw.cpp')
    pages = (f'mkdir ui\n{cl.replace("/DIMGUI_DISABLE_DEBUG_TOOLS", "")} /Foui\\ {ui} "{SRC}\\tests\\ui_test.cpp" {core} {noted} /Fe:ui.exe /link user32.lib || exit /b 1\n.\\ui.exe {shots} || exit /b 1\n'
             + "".join(f'.\\ui.exe {shots} lang={l} || exit /b 1\n' for l in LANGS))      # every page at every size again in each language
    pair = (f'mkdir pair\n{cl.replace(" /guard:cf", "")} /Fopair\\ {ui.replace("imgui_parts.h", "../../sdk/imconfig_game.h")} /DIMGUI_DISABLE_DEBUG_TOOLS /I "{TYPES}" /I "{TYPES}\\..\\game" "{SRC}\\tests\\pair_test.cpp" "{SRC}\\game\\lock.cpp" "{SRC}\\game\\catalog.cpp" "{SRC}\\core\\lock_rules.cpp" {core} "{TYPES}\\types.cpp" "{TYPES}\\..\\game\\bar.cpp" "{TYPES}\\favourites.cpp" "{TYPES}\\match.cpp" "{TYPES}\\spec.cpp" "{TYPES}\\stock.cpp" "{TYPES}\\toml.cpp" {im} /Fe:pair\\pair.exe /link user32.lib || exit /b 1\n'
            f'.\\pair\\pair.exe "{exe}" money_matters || exit /b 1\n.\\pair\\pair.exe "{exe}" vehicle_search || exit /b 1\n')      # with the other mod of the same pages, in both load orders
    others = " ".join(f'"{SRC}\\game\\{f}.cpp"' for f in ("catalog", "lock", "net", "panel", "pay", "rescue", "respawn", "together", "upgrades", "watch"))
    power = (f'mkdir power\n{cl} /Fopower\\ {ui} "{SRC}\\tests\\switch_test.cpp" {others} {core} "{SRC}\\core\\lock_rules.cpp" {im} /Fe:power\\power.exe /link user32.lib || exit /b 1\n.\\power\\power.exe || exit /b 1\n')      # the whole mod but Steam: switched off and on
    load = f'{cl} "{SRC}\\tests\\load_dll.cpp" /Fe:load_dll.exe || exit /b 1\n.\\load_dll.exe money_matters{end}.dll || exit /b 1\n'
    bat = pathlib.Path(t, "b.bat")
    bat.write_text(f'@echo off\ncall "{VC}" >nul 2>nul\ncd /d "{t}"\n'
                   f'{cl} "{SRC}\\tests\\tests.cpp" {core} /Fe:tests.exe || exit /b 1\n'
                   f'.\\tests.exe "{exe}" || exit /b 1\n'
                   f'mkdir lock\n{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\lock_sim.cpp" "{SRC}\\game\\lock.cpp" "{SRC}\\core\\lock_rules.cpp" {core} /Folock\\ /Fe:lock.exe /link user32.lib || exit /b 1\n.\\lock.exe || exit /b 1\n'
                   f'{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\respawn_sim.cpp" "{SRC}\\game\\respawn.cpp" /Fe:respawn.exe || exit /b 1\n.\\respawn.exe || exit /b 1\n'
                   f'{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\pay_sim.cpp" "{SRC}\\game\\pay.cpp" /Fe:pay.exe || exit /b 1\n.\\pay.exe || exit /b 1\n'
                   f'mkdir ups\n{cl} /I "{LOADER}\\sdk" "{SRC}\\tests\\upgrade_sim.cpp" "{SRC}\\game\\upgrades.cpp" "{SRC}\\core\\upgrade_rules.cpp" /Foups\\ /Fe:ups\\ups.exe /link user32.lib || exit /b 1\n'
                   f'"%CD%\\ups\\ups.exe" || exit /b 1\n'
                   + power + pages + pair + ("" if "test" in sys.argv else dll + load))
    if "power" in sys.argv: bat.write_text(f'@echo off\ncall "{VC}" >nul 2>nul\ncd /d "{t}"\n' + power)
    if "ui" in sys.argv: bat.write_text(f'@echo off\ncall "{VC}" >nul 2>nul\ncd /d "{t}"\n' + pages)
    if "pair" in sys.argv: bat.write_text(f'@echo off\ncall "{VC}" >nul 2>nul\ncd /d "{t}"\n' + pair)      # that test alone
    if subprocess.run(["cmd", "/c", str(bat)]).returncode: sys.exit(f"build failed ({exe.parent.name})")
with tempfile.TemporaryDirectory() as t:
    if not FONTS:                                        # with other fonts the test would find overlaps that the game does not have
        subprocess.run([sys.executable, "-I", str(LOADER / "tools/dt_files.py"), "--game", r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town", "--out", t + "/game", "get", "fonts/*.ttf"], stdout=subprocess.DEVNULL)
        if pathlib.Path(t, "game/fonts/Roboto-Regular.ttf").is_file(): FONTS = pathlib.Path(t, "game/fonts").as_posix()
        else: sys.exit("the game's fonts are missing (tools/dt_files.py get): give fonts=<folder>")
    for end, flag, exe in BUILDS:
        pathlib.Path(t, end or "public").mkdir()
        make(str(pathlib.Path(t, end or "public")), end, flag, exe)
    if {"test", "pair", "power", "ui"} & {*sys.argv}: sys.exit()
    shutil.rmtree(OUT, ignore_errors=True)
    (OUT / "docs").mkdir(parents=True)
    for end, flag, exe in BUILDS: shutil.copy2(pathlib.Path(t, end or "public", f"money_matters{end}.dll"), OUT)
    for f in ("mod.toml", "README.txt"): shutil.copy2(SRC / "mod" / f, OUT)
    shutil.copy2(SRC / "mod/THIRD_PARTY.txt", OUT / "docs")          # the loader takes files elsewhere for replacements of the game's
ZIP = OUT.parent / f"money_matters_{version}.zip"        # the release: unpack into <game>/mods
with zipfile.ZipFile(ZIP, "w", zipfile.ZIP_DEFLATED) as z:
    for f in sorted(OUT.rglob("*")):
        if not f.is_file(): continue
        i = zipfile.ZipInfo(f"{OUT.name}/{f.relative_to(OUT).as_posix()}", (2026, 1, 1, 0, 0, 0))      # one date for all: the same source gives the same zip
        i.compress_type, i.external_attr = zipfile.ZIP_DEFLATED, 0o644 << 16
        z.writestr(i, f.read_bytes())
print("built", OUT, ZIP)
