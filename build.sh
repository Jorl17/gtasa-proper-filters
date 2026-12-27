#!/bin/sh
# Builds proper-filters. The compilers of llvm-mingw must be in PATH.
set -e
cd "$(dirname "$0")"
i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror -shared -s -static filters.c -o AppRecipes.ProperShadersFilters.asi
