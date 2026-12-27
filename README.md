# AppRecipes.ProperShadersFilters.asi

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
