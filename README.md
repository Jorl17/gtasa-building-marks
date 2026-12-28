# Building Marks

Shows faint marks on the minimap and on the map of the pause menu for the buildings of [Walk-in Rooms](https://github.com/Jorl17/gtasa-walk-in-rooms), so you can see where you can walk in. Each mark has the shape of the building.

This is one part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). If you have the Steam or the Rockstar version, downgrade it to 1.0 US first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [Walk-in Rooms](https://github.com/Jorl17/gtasa-walk-in-rooms), which contains the places.
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), to build the add-on. There is no finished file to download yet.

## Install

This add-on is only useful together with [Walk-in Rooms](https://github.com/Jorl17/gtasa-walk-in-rooms). Without them there are no marks.

1. Install everything under "What you need".
2. Download this repository and build the add-on, see [Build and tests](#build-and-tests). You get the file `AppRecipes.BuildingMarks.asi`.
3. Close the game. Make a new folder in `modloader`, for example `modloader/Building Marks`, and copy `AppRecipes.BuildingMarks.asi` and `AppRecipes.BuildingMarks.ini` into it.
4. Start the game. Then open `AppRecipes.BuildingMarks.log`, which is in the same folder. The line `1.1.0 is on.` means that the add-on works.

To remove the add-on, delete that folder.

I normally install my whole game with [App Recipes](https://github.com/Jorl17/app-recipes), my personal installer. You do not need it here.

## Settings

The settings are in `AppRecipes.BuildingMarks.ini`, under `[Marks]`:

- `Enabled`: 0 switches the marks off.
- `Size`: the smallest size of a mark when the map is zoomed out. 1 is about 5 pixels on a 4K screen.
- `Strength`: from 0, which is invisible, to 1, which is solid.
- `Colour`: red, green and blue, each from 0 to 255.

Do not edit the `[Buildings]` section by hand, because `footprints.py` replaces it. With [Settings Menu](https://github.com/Jorl17/gtasa-settings-menu) you can change `Enabled` and `Strength` while you play.

## How it works

**Where the places come from.** We read the places from the settings file of [Walk-in Rooms](https://github.com/Jorl17/gtasa-walk-in-rooms), which contains the position and the size of each room. A mark needs the outline of the whole building, which is often larger than the room. These outlines are in the `[Buildings]` section of our own settings file, and `footprints.py` writes them. For a building without a line there, we use the outline of the room.

**Drawing.** We draw the marks after the map and before the icons, so the icons and the arrow of the player stay visible on top. For the positions we call the same functions as the game does for the other icons. Mods such as [V HUD](https://www.mixmods.com.br/2019/04/gta-v-hud-by-dk22pac-next-gen-old-gen/) and [Widescreen Fix](https://github.com/ThirteenAG/WidescreenFixesPack) replace parts of these functions, so the marks also fit their maps.

A plugin that changes our settings while the game runs, such as [Settings Menu](https://github.com/Jorl17/gtasa-settings-menu), can call the exported function `AppRecipes_ReadSettings` afterwards.

### Addresses in gta_sa.exe 1.0 US

We read, call or change these addresses:

| Address | Name in the source | What it is |
|---|---|---|
| `0x53E981` | `GAME_PROCESS_CALL` | in Idle: call CGame::Process |
| `0x575B44` | `MENU_CALL` | in CMenuManager::PrintMap: call CRadar::DrawBlips |
| `0x5832F0` | `LIMIT` | CRadar::LimitRadarPoint |
| `0x583350` | `LIMIT_TO_MAP` | CRadar::LimitToMap |
| `0x583389` | `MENU_SCALE` | in CRadar::LimitToMap: fmul with the factor for the width of the screen |
| `0x583480` | `TO_SCREEN` | CRadar::TransformRadarPointToScreenSpace |
| `0x583530` | `TO_RADAR` | CRadar::TransformRealWorldPointToRadarSpace |
| `0x58AA2D` | `RADAR_JUMP` | the end of CHud::DrawRadar: jmp CRadar::DrawBlips |
| `0x7285B0` | `DRAW_POLYGON` | CSprite2d::Draw2DPolygon |
| `0xB72914` | `AREA` | 0 when the player is outdoors |
| `0xBA8314` | `RADAR_RANGE` | metres from the middle of the minimap to its edge |
| `0xBAA248` | `RADAR_MIDDLE` | the middle of the minimap |

## Build and tests

Put the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) in `PATH` and run this in a shell such as [Git Bash](https://git-scm.com/downloads):

    sh build.sh

To write the outlines again for your own package of [Walk-in Rooms](https://github.com/Jorl17/gtasa-walk-in-rooms), put this folder into your copy of `gtasa-walk-in-rooms`, next to the folder `walk-in-rooms`, whose kit we use to read the map. Then give `build.sh` the settings file of the package. This needs [Python 3](https://www.python.org) with [NumPy](https://github.com/numpy/numpy):

    sh build.sh <AppRecipes.WalkInRooms.ini>

The test draws the marks on stand-ins for the maps of the game. For this you need the settings file of a package of [Walk-in Rooms](https://github.com/Jorl17/gtasa-walk-in-rooms), which is not in this repository because it is written when you build the rooms:

    test_marks.exe <AppRecipes.WalkInRooms.ini> <AppRecipes.BuildingMarks.ini>

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods belong to their authors. This project has no connection to them.
