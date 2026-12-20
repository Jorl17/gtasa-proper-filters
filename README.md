# AppRecipes.ProperShadersFilters.asi

Extra colour filter styles for SA Proper Shaders 12-26, picked in F4 > PostFX > Color filter.

The styles are in kStyles in filters.c: PS2 Light, PS2 Brighter, PS2 Brightest, PS2 Soft Tint and PC/Xbox
Brighter, as ColorFilter 3 to 7. Each is one of Proper Shaders' filters with amounts added to ScreenExpOffset_Day,
ScreenExpOffset_Night, WhitePointOverride and GammaOffset and a factor for ColorFilterIntensity, over the values in
the ini.

The add-on also fades the sun's star (StarFlare_Sun) in and out over about a third of a second when buildings, cars
or objects pass in front of the sun. Proper Shaders hides it in steps of 20 % within one frame. PORTING.md, section 6,
explains how and lists the addresses.

At start the add-on writes the names into the list after ColorFilter in "ProperShaders - PostFX.ini", from which the
F4 editor builds the dropdown. test_list.c runs that step on a copy of an ini.

Build with llvm-mingw:

    i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror -shared -s -static filters.c -o AppRecipes.ProperShadersFilters.asi

It hooks the function at 0x100e8ce0 in ProperShaders.asi 12-26 and checks that function's first bytes first. With any
other version it writes a line to AppRecipes.ProperShadersFilters.log in the Proper Shaders folder and does nothing.
