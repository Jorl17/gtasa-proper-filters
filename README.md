# Proper Shaders Filters

Adds 14 colour filters to [SA Proper Shaders](https://www.patreon.com/djjr). Most of them are brighter versions of the PS2 filter, and some make lamps, signs and windows brighter at night on an HDR screen. The star around the sun also fades in and out smoothly when a building passes in front of it.

This is one part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). If you have the Steam or the Rockstar version, downgrade it to 1.0 US first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [SA Proper Shaders](https://www.patreon.com/djjr) 12-26 by Junior_Djjr and Jéssica Natália.
- Optional: [HDR Output](https://github.com/Jorl17/gtasa-hdr-output), for the filters with "HDR lights" in their name. Without it, they look like the filters that they are named after.
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), to build the add-on. There is no finished file to download yet.

## Install

1. Install everything under "What you need".
2. Download this repository and build the add-on, see [Build and tests](#build-and-tests). You get the file `AppRecipes.ProperShadersFilters.asi`.
3. Close the game. Make a new folder in `modloader`, for example `modloader/Proper Shaders Filters`, and copy `AppRecipes.ProperShadersFilters.asi` into it.
4. Start the game. Press F4 in the game and choose a filter under PostFX > Color filter. When the new filters are not in the list, open `AppRecipes.ProperShadersFilters.log`. For this add-on, the log is in the folder of [Proper Shaders](https://www.patreon.com/djjr). The line `Extra colour filters on.` means that the add-on works.

To remove the add-on, first choose one of the original filters in the F4 menu, and then delete the folder.

I normally install my whole game with [App Recipes](https://github.com/Jorl17/app-recipes), my personal installer. You do not need it here.

## Settings

You choose the filter in the F4 menu of [Proper Shaders](https://www.patreon.com/djjr), and this add-on has no settings file.

**The correction of the glow at night** is optional. It needs a changed copy of the file `RockstarFilters.psfx` of [Proper Shaders](https://www.patreon.com/djjr). This file belongs to its authors, so you make the copy yourself, with [Python 3](https://www.python.org):

    python tools/build_shader.py <original RockstarFilters.psfx> <output file>

Then keep a backup of the original in `resources/shaders` of [Proper Shaders](https://www.patreon.com/djjr), and replace it with the new file. With the original file, the corrected filters look like "PS2 Light Old".

## How it works

**The filters.** [Proper Shaders](https://www.patreon.com/djjr) reads its colour filter in the function at `0x100E8CE0` and allows only the numbers 0 to 2. We raise this limit and give the numbers 3 to 16 a meaning. Each of our filters is one of the original ones with changes to the exposure by day and night, the white point, the gamma and the strength of the filter. They are in `kStyles` in `filters.c`. When the game starts, we write their names into the comment after `ColorFilter` in `settings/ProperShaders - PostFX.ini` of [Proper Shaders](https://www.patreon.com/djjr), because the F4 editor builds its list from that comment.

**Glow at night.** At night, the PS2 filter turns the glow around street lamps into flat cyan discs. "PS2 Light" and the filters whose names start with "PS2 Light," correct this, and "PS2 Light Old" does not. The correction needs a changed shader file, see [Settings](#settings).

**HDR lights.** We export the function `AppRecipesHdrLights`, from which [HDR Output](https://github.com/Jorl17/gtasa-hdr-output) reads in every frame how much brighter the lamps should be.

**The star of the sun.** [Proper Shaders](https://www.patreon.com/djjr) tests five points around the sun in each frame, so the star has only the strengths 0, 20, 40, 60, 80 and 100 % and jumps between them. We turn this test off and check the way to the sun with the function of the game. The star then fades over about a third of a second.

We change [Proper Shaders](https://www.patreon.com/djjr) in memory, and only when the first bytes of the function are those of version 12-26. [PORTING.md](PORTING.md) lists all places and how to find them in another version.

### Addresses in gta_sa.exe 1.0 US

We read, call or change these addresses:

| Address | Name in the source | What it is |
|---|---|---|
| `0x56A490` | `GAME_LINE_OF_SIGHT_CLEAR` | CWorld::GetIsLineOfSightClear |
| `0x8D12C0` | `GAME_NIGHT_BALANCE` | how much of the night colours is used, from 0 by day to 1 at night |
| `0xB6F028` | `GAME_CAMERA` | TheCamera |
| `0xB79FD0` | `GAME_STORED_VALUE` | CTimeCycle::m_CurrentStoredValue |
| `0xB7CA50` | `GAME_VECTOR_TO_SUN` | CTimeCycle::m_VectorToSun |

### Offsets in ProperShaders.asi 12-26

The offsets count from the start of the loaded file:

| Address | Name in the source | What it is |
|---|---|---|
| `0xE8CE0` | `READ_FILTERS_RVA` | reads the settings of the colour filter |

## Build and tests

Put the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) in `PATH` and run this in a shell such as [Git Bash](https://git-scm.com/downloads):

    sh build.sh

`build.sh` builds only the add-on.

`test_list.c` writes the names of the filters into a copy of `ProperShaders - PostFX.ini`. It has no checks of its own. Compare the file before and after: only the list after `ColorFilter` may be different, and a second run must change nothing.

    i686-w64-mingw32-clang -O1 -static -o test_list.exe test_list.c
    test_list.exe <copy of ProperShaders - PostFX.ini> <log file>

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods belong to their authors. This project has no connection to them.
