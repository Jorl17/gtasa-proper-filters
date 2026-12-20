# AppRecipes.ProperShadersFilters.asi

Extra colour filter styles for SA Proper Shaders 12-26, picked in F4 > PostFX > Color filter.

- 3 = PS2 Brighter (App Recipes): the PS2 filter with ScreenExpOffset_Day +1.5, ScreenExpOffset_Night +1.0 and
  GammaOffset +0.15 over the values in "ProperShaders - PostFX.ini".

The dropdown entry comes from the comment after ColorFilter in that ini:
`{0=Neutral|1=PC/Xbox|2=PS2|3=PS2 Brighter (App Recipes)}`.

Build with llvm-mingw:

    i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror -shared -s -static filters.c -o AppRecipes.ProperShadersFilters.asi

It hooks the function at 0x100e8ce0 in ProperShaders.asi 12-26 and checks that function's first bytes first. With any
other version it writes a line to AppRecipes.ProperShadersFilters.log in the Proper Shaders folder and does nothing.
