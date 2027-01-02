"""The ropes that the rescue pay looks at, in the game's own world. Run: python -I mods/money_matters_src/tests/rope_world.py [public|staging5]
A chain and a winch line between two machines, made by the game's own code and read by game/rescue.cpp. Works on a copy of the game's data in a temp folder; opens no window."""
import pathlib, shutil, subprocess, sys, tempfile
HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
IM = ROOT / "vendor/DirtTownModLoader/third_party/imgui-1.92.9-docking"
VC = r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
BUILDS = {"public": ("", "8bc760ee0dcf", pathlib.Path(r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town")), "staging5": (" /DT7_STAGING5", "d92831bb5c11", pathlib.Path(r"C:\DirtTownBeta"))}
SITE = 'name = "one"\n[site]\ncells = 512\ncell_size = 0.25\nbase = 0.0\nlayers = [\n  { material = "dirt", thickness = 3, density = 1 },\n]\n'
bad = 0
for build in [a for a in sys.argv[1:] if a in BUILDS] or list(BUILDS):
    flag, number, game = BUILDS[build]
    print("==", build, flush=True)
    with tempfile.TemporaryDirectory() as t:
        t = pathlib.Path(t)
        shutil.copy2(game / "data.pack", t); shutil.copytree(game / "shaders", t / "shaders"); (t / "out").mkdir()
        (t / "site.toml").write_text(SITE + "".join(f"[{m}]\nx = 92\nz = {z}\nyaw_deg = 0\n" for m, z in (("dozer", 50), ("truck", 62))))
        cl = (f'cl /nologo /O2 /MT /EHa /std:c++20 /utf-8 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS{flag} /W3 /I "{HERE.parent}\\game" /I "{HERE.parent}\\core" /I "{ROOT}\\mods\\shared\\t7_keys" /I "{ROOT}\\mods\\vehicle_search_src\\core" '
              f'/I "{ROOT}\\vendor\\DirtTownModLoader\\sdk" /I "{IM}" "{HERE}\\rope_world.cpp" /Fe:rw.exe')
        (t / "b.bat").write_text(f'@echo off\ncall "{VC}" >nul 2>nul\ncd /d "{t}"\n{cl} || exit /b 1\n')
        if subprocess.run(["cmd", "/c", str(t / "b.bat")]).returncode: sys.exit("build failed")
        r = subprocess.run([str(t / "rw.exe"), str(ROOT / "reference/builds" / number / "dirttown.exe"), "site.toml", "0", "1"], cwd=t, capture_output=True, text=True, errors="replace", timeout=600)
        print(r.stdout[max(r.stdout.find("site built"), 0):].replace("site built", "").strip() or r.stderr[-800:], flush=True); bad += r.returncode != 0
        if r.returncode: print(r.stderr[-1500:])
sys.exit(f"{bad} FAILED" if bad else 0)
