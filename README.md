# Proper Shaders Filters

More colour filters for [SA Proper Shaders](https://www.patreon.com/djjr).

An add-on for GTA San Andreas. It is part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game. That repository lists all the parts.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). Other versions have other addresses, and Steam and Rockstar copies must be downgraded first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [SA Proper Shaders](https://www.patreon.com/djjr) 12-26 by Junior_Djjr and Jéssica Natália.

## Install

1. Install everything under "What you need".
2. Build the add-on, see "Build". There are no ready builds here yet.
3. Close the game and put the `.asi` file into a new folder in `modloader`, for example `modloader/Proper Shaders Filters/`.
4. Start the game. The `.log` file next to the add-on says whether it works. To remove the add-on, delete the file again.

I install my own setup with [App Recipes](https://github.com/Jorl17/app-recipes), my personal tool that puts a whole modded game together from a recipe. You do not need it for this add-on.

## Details

Extra colour filter styles for SA Proper Shaders 12-26, picked in F4 > PostFX > Color filter.

The styles are in kStyles in filters.c, as ColorFilter 3 to 16. Each is one of Proper Shaders' filters with amounts
added to ScreenExpOffset_Day, ScreenExpOffset_Night, WhitePointOverride and GammaOffset and a factor for
ColorFilterIntensity, over the values in the ini.

At night the PS2 filter turns the glow around street lamps into flat cyan discs. PS2 Light and the four styles named
"PS2 Light, ..." correct that, and PS2 Light Old does not. The correction is in shader/ps2_filter.hlsl and is off by
day. It requires our version of Proper Shaders' RockstarFilters.psfx in resources\shaders, made with

    python tools/build_shader.py <original RockstarFilters.psfx> <output file>

With the original file, those styles look like PS2 Light Old.

The styles with "HDR lights" in the name look like the style they are named after, and lamps, their glow, signs and
windows are brighter in HDR at night. This requires AppRecipes.HdrOutput.asi, which reads the amount from the exported
function AppRecipesHdrLights on every frame. In SDR they look the same as that style.

The add-on also fades the sun's star (StarFlare_Sun) in and out over about a third of a second when buildings, cars
or objects pass in front of the sun. Proper Shaders hides it in steps of 20 % within one frame. PORTING.md, section 6,
explains how and lists the addresses.

At start the add-on writes the names into the list after ColorFilter in "ProperShaders - PostFX.ini", from which the
F4 editor builds the dropdown. test_list.c runs that step on a copy of an ini.

Build with llvm-mingw:

    i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror -shared -s -static filters.c -o AppRecipes.ProperShadersFilters.asi

It hooks the function at 0x100e8ce0 in ProperShaders.asi 12-26 and checks that function's first bytes first. With any
other version it writes a line to AppRecipes.ProperShadersFilters.log in the Proper Shaders folder and does nothing.

## Addresses

What we read, call or change in `gta_sa.exe` 1.0 US, with the names from the source:

| Address | Name | |
|---|---|---|
| `0x56A490` | `GAME_LINE_OF_SIGHT_CLEAR` |  |
| `0x8D12C0` | `GAME_NIGHT_BALANCE` |  |
| `0xB6F028` | `GAME_CAMERA` |  |
| `0xB79FD0` | `GAME_STORED_VALUE` |  |
| `0xB7CA50` | `GAME_VECTOR_TO_SUN` |  |

Tests: `test_list.c`. The comment at the top of each one says how to run it.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods to their authors. This project has no connection to them.
