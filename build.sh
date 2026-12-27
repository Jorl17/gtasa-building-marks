#!/bin/sh
# Builds AppRecipes.BuildingMarks.asi and its test. The compilers of llvm-mingw must be in PATH.
#     sh build.sh [AppRecipes.WalkInRooms.ini]
# With the settings of a package of Walk-in Rooms, we also write the outlines of its buildings to our INI file.
set -e
[ -z "$1" ] || rooms=$(realpath "$1")
cd "$(dirname "$0")"
i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror -shared -static -s -o AppRecipes.BuildingMarks.asi building_marks.c
i686-w64-mingw32-clang -O1 -Wall -Wextra -Werror -Wno-unused-function -static -o test_marks.exe test_marks.c
[ -z "$rooms" ] || python footprints.py "$rooms"
