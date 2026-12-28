# Money Matters 1.3

A mod for the game Dirt Town, by T7. A scoreboard for you and your friends: who made the most from delivering, per save and overall, with player cards, badges to earn and what your hours went into.

This repository holds the full source code of `money_matters.dll`, the only program file in the mod.

## Build it

You need Windows and Visual Studio 2022 or newer (the free Community edition is enough) with the workload "Desktop development with C++".

1. Download or clone this repository.
2. Run `build.bat`.
3. The finished mod is in `build\money_matters`: the DLL, `mod.toml` and `README.txt`, and the licences in `docs`.

Nothing is downloaded during the build. All code it needs is in this repository. Two builds of the same source are not the same to the byte, as the compiler puts the time of the build in the file.

## Build it with the tests

`python -I mods\money_matters_src\build.py` runs the tests first and then makes the release zip in `mods`. It needs Python 3.11 or newer and an installed copy of the game, which the tests only read. The paths to Visual Studio and the game are at the top of that file; change them if yours are elsewhere.

## Install it

Copy the folder `money_matters` into the `mods` folder of the game. It needs the [Dirt Town Mod Loader](https://www.nexusmods.com/dirttown/mods/87) 4.1.0 or newer, which loads the DLL. How to use the mod is in `README.txt`.

## What the DLL does

- It runs inside the game and is loaded by the mod loader. It is made for game build 8bc760ee0dcf and stays off on any other build.
- It changes the running game in memory only. The game's own files are not changed.
- Its settings and data are in the game's folder `mod_configs`.
- Sends scores and player cards only to the players in the same session, through Steam. No server, no download, no update check.

## What is where

Some comments name DESIGN.md or RE_NOTES.md. Those are my own working notes and are not needed to build the mod.

| Folder | Content |
|---|---|
| `mods/money_matters_src` | The mod's own source code and its tests |
| `mods/vehicle_search_src/core` | The rules that tell what type a vehicle is, shared with my mod Vehicle Search |
| `vendor/DirtTownModLoader/sdk` | Headers of the Dirt Town Mod Loader, by veilednet (MIT licence) |
| `vendor/DirtTownModLoader/third_party` | Dear ImGui, by Omar Cornut (MIT licence) |

The mod's own code is by T7, written with an AI assistant (Claude, by Anthropic). It is shown here for review. Please ask before you use it elsewhere.
