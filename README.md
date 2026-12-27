# Building Marks

Faint marks on the minimap and the map for the buildings that you can walk into with the walk-in rooms.

An add-on for GTA San Andreas. It is part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game. That repository lists all the parts.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). Other versions have other addresses, and Steam and Rockstar copies must be downgraded first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- Walk-in Rooms ([gtasa-walk-in-rooms](https://github.com/Jorl17/gtasa-walk-in-rooms)), whose settings contain the places.

## Install

1. Install everything under "What you need".
2. Build the add-on, see "Build". There are no ready builds here yet.
3. Close the game and put the `.asi` file and the `.ini` file into a new folder in `modloader`, for example `modloader/Building Marks/`.
4. Start the game. The `.log` file next to the add-on says whether it works. To remove the add-on, delete the files again.

It is only useful together with the walk-in rooms.

I install my own setup with [App Recipes](https://github.com/Jorl17/app-recipes), my personal tool that puts a whole modded game together from a recipe. You do not need it for this add-on.

## How it works

AppRecipes.BuildingMarks.asi 1.1.0: faint marks at the buildings of App Recipes Walk-in Rooms, on the minimap and on the map of the pause
menu, in GTA San Andreas 1.0 US.

A mark has the outline of its building. We read the places from the settings of Walk-in Rooms, which contain the size of each room, and
the outlines of the buildings that are larger than their room from the [Buildings] section of our INI file, which footprints.py writes.
We draw the marks after the map and before the icons, so the icons and the arrow of the player stay clear.
Call AppRecipes_ReadSettings after changing the settings while the game runs.

## Settings

`AppRecipes.BuildingMarks.ini` has the settings, each with an explanation.

## Build

`sh build.sh`, with the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (i686) in `PATH`.

Tests: `test_marks.c`. The comment at the top of each one says how to run it.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods to their authors. This project has no connection to them.
