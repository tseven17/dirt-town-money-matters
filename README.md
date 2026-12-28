# Money Matters 1.5

A mod for the game Dirt Town, by T7. Jobs with deadlines and bonuses, your own company, and a scoreboard of who made the most from delivering, per save and overall, with player cards and badges.

This repository holds the full source code of `money_matters.dll`, the only program file in the mod.

## Build it

You need Windows and Visual Studio 2022 or newer (the free Community edition is enough) with the workload "Desktop development with C++".

1. Download or clone this repository.
2. Run `build.bat`.
3. The finished mod is in `build\money_matters`: the DLL, `mod.toml` and `README.txt`, and the licences in `docs`.

Nothing is downloaded during the build. All code it needs is in this repository.

## Check that the released file is this source

The same source and the same compiler give the same file, byte for byte. `build.bat` prints the SHA-256 of the DLL it made. For version 1.5, built with the MSVC 14.52.37025 tools, `money_matters.dll` is:

`ae9105ffd8e8a4ff56738682d5de7412f754bf1a66a4f75a2d09f32601812e76`

Another version of the compiler gives another file. `certutil -hashfile money_matters.dll SHA256` shows the number of the DLL you downloaded.

## If a virus scanner reports it

The DLL changes how a running game works, is new and has no paid signature. Some scanners guess that such a file could be harmful. The names they give are generic ones ("Gen", "Variant"). You can read all of its code here and build it yourself.

## Build it with the tests

`python -I mods\money_matters_src\build.py` runs the tests first, builds the same DLL as `build.bat`, checks that it loads, and makes the release zip in `mods`. It needs Python 3.11 or newer and an installed copy of the game, which the tests only read. The paths to Visual Studio and the game are at the top of that file; change them if yours are elsewhere.

## Install it

Copy the folder `money_matters` into the `mods` folder of the game. It needs the [Dirt Town Mod Loader](https://www.nexusmods.com/dirttown/mods/87) 4.1.0 or newer, which loads the DLL. How to use the mod is in `README.txt`.

## What the DLL does

- It runs inside the game and is loaded by the mod loader. It is made for game build 8bc760ee0dcf and stays off on any other build.
- It changes the running game in memory only. The game's own files are not changed.
- Its settings and data are in the game's folder `mod_configs`. It writes nowhere else.
- It opens no logs, logbook, account or save files of the game. Of other mods it reads `mod.toml` and the file of a machine, found through the game's own list of loaded mods, to know its type and price.
- It watches the game's own save calls to know when a purchase is safely stored. It does not change what is saved.
- It asks the Steam client the game already runs with for player names, levels and small pictures.
- Sends scores, player cards, jobs and companies only to the players in the same session, through Steam. No server, no download, no update check.

## What is where

Some comments name DESIGN.md or RE_NOTES.md. Those are my own working notes and are not needed to build the mod.

| Folder | Content |
|---|---|
| `mods/money_matters_src` | The mod's own source code and its tests |
| `mods/vehicle_search_src/core` | The rules that tell what type a vehicle is, shared with my mod Vehicle Search |
| `vendor/DirtTownModLoader/sdk` | Headers of the Dirt Town Mod Loader, by veilednet (MIT licence) |
| `vendor/DirtTownModLoader/third_party` | Dear ImGui, by Omar Cornut (MIT licence) |

The mod's own code is by T7, written with an AI assistant (Claude, by Anthropic). It is shown here for review. Please ask before you use it elsewhere.
