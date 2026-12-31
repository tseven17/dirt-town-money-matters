# Money Matters 2.5

A mod for the game Dirt Town, by T7. A scoreboard of who made the most from delivering, per save and overall, with contests, player cards, badges and machine upgrades, and rules for the host: who is paid, bought vehicles, teleporting.

This repository holds the full source code of the mod's two program files, made from the same code: `money_matters.dll` for the public game and `money_matters_staging5.dll` for its beta branch staging5. Each rests in the other game.

## Build it

You need Windows and Visual Studio 2022 or newer (the free Community edition is enough) with the workload "Desktop development with C++".

1. Download or clone this repository.
2. Run `build.bat`.
3. The finished mod is in `build\money_matters`: the two DLLs, `mod.toml` and `README.txt`, and the licences in `docs`.

Nothing is downloaded during the build. All code it needs is in this repository.

## Check that the released file is this source

The same source and the same compiler give the same file, byte for byte: `build.bat` prints the SHA-256 of both DLLs. For the released version, built with the MSVC 14.52.37025 tools, it is `23d45fde36b936a4875d543ebca289d413cd7f4dd06173dfb75872402bd7c036`. For `money_matters_staging5.dll`: `f928525db7a0629518f2beafa83962b996027138f2ca88e437a66e0f47952495`.

Another version of the compiler gives another file. `certutil -hashfile money_matters.dll SHA256` shows the number of the DLL you downloaded.

## If a virus scanner reports it

The DLL changes how a running game works, is new and has no paid signature. Some scanners guess that such a file could be harmful. The names they give are generic ones ("Gen", "Variant"). You can read all of its code here and build it yourself.

## Build it with the tests

`python -I mods\money_matters_src\build.py` runs the tests first, builds the same DLL as `build.bat`, checks that it loads, and makes the release zip in `mods`. It needs Python 3.11 or newer and `dirttown.exe` of both game builds, which the tests only read. The paths to Visual Studio and to them are at the top of that file; change them if yours are elsewhere. One of the tests runs this mod together with my mod Vehicle Search and needs its source too, which is not in this repository. `build.bat` needs none of that.

## Install it

Copy the folder `money_matters` into the `mods` folder of the game. It needs the [Dirt Town Mod Loader](https://www.nexusmods.com/dirttown/mods/87) 4.1.0 or newer (4.1.7 or newer on staging5), which loads the DLL. How to use the mod is in `README.txt`.

## What the DLL does

- It runs inside the game and is loaded by the mod loader. It is made for the game builds 8bc760ee0dcf (public) and d92831bb5c11 (beta branch staging5) and stays off on any other build.
- It changes the running game in memory only. The game's own files are not changed.
- Its settings and data are in the game's folder `mod_configs`. It writes nowhere else.
- It opens no logs, logbook, account or save files of the game. It opens no files of other mods.
- It watches the game's own save calls to know when a purchase is safely stored. It does not change what is saved.
- It asks the Steam client the game already runs with for player names and ids.
- For upgrades it changes the numbers of the machine you drive (power, force, speed) for each step of the simulation and puts them back after it.
- It sends scores, player cards and the host's rules only to the players in the same session, through Steam. No server, no download, no update check.

## What is where

Some comments name DESIGN.md or RE_NOTES.md. Those are my own working notes and are not needed to build the mod.

| Folder | Content |
|---|---|
| `mods/money_matters_src` | The mod's own source code and its tests |
| `mods/vehicle_search_src/core` | The rules that tell what type a vehicle is, shared with my mod Vehicle Search |
| `mods/shared/t7_keys` | The two game builds and the list of keys on the game's Controls page, shared by all T7 mods |
| `vendor/DirtTownModLoader/sdk` | Headers of the Dirt Town Mod Loader, by veilednet (MIT licence) |
| `vendor/DirtTownModLoader/third_party` | Dear ImGui, by Omar Cornut (MIT licence) |

The mod's own code is by T7, written with an AI assistant (Claude, by Anthropic). It is shown here for review. Please ask before you use it elsewhere.
