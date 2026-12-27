/* AppRecipes.BuildingMarks.asi 1.1.0: faint marks at the buildings of App Recipes Walk-in Rooms, on the minimap and on the map of the pause
 * menu, in GTA San Andreas 1.0 US.
 *
 * A mark has the outline of its building. We read the places from the settings of Walk-in Rooms, which contain the size of each room, and
 * the outlines of the buildings that are larger than their room from the [Buildings] section of our INI file, which footprints.py writes.
 * We draw the marks after the map and before the icons, so the icons and the arrow of the player stay clear.
 * Call AppRecipes_ReadSettings after changing the settings while the game runs. */

#include <windows.h>
#include "plugin_log.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float x, y; } Flat;
typedef struct { uint8_t red, green, blue, alpha; } Colour;
typedef void(__cdecl *Function)(void);

#ifndef MARKS_TEST
#define GAME_PROCESS_CALL ((uint8_t *)0x53E981u) /* in Idle: call CGame::Process */
#define RADAR_JUMP ((uint8_t *)0x58AA2Du)        /* the end of CHud::DrawRadar: jmp CRadar::DrawBlips */
#define MENU_CALL ((uint8_t *)0x575B44u)         /* in CMenuManager::PrintMap: call CRadar::DrawBlips. V HUD has its own function there. */
#define MENU_SCALE ((uint8_t *)0x583389u)        /* in CRadar::LimitToMap: fmul with the factor for the width of the screen */
/* The calculations of the game. V HUD and Widescreen Fix replace parts of them, so our marks fit their maps too. */
#define TO_RADAR ((void(__cdecl *)(Flat *, const Flat *))0x583530u)  /* CRadar::TransformRealWorldPointToRadarSpace */
#define LIMIT ((float(__cdecl *)(Flat *))0x5832F0u)                  /* CRadar::LimitRadarPoint. It returns at most 1 for a point on the minimap. */
#define TO_SCREEN ((void(__cdecl *)(Flat *, const Flat *))0x583480u) /* CRadar::TransformRadarPointToScreenSpace */
#define LIMIT_TO_MAP ((void(__cdecl *)(float *, float *))0x583350u)  /* CRadar::LimitToMap moves a point in pixels to the edge of the pause map. */
#define SCREEN_WIDTH (*(const int *)0xC17044u)
#define SCREEN_HEIGHT (*(const int *)0xC17048u)
/* TO_SCREEN returns units of the menu on the pause map. These factors of the game times the size of the screen make pixels of them. */
#define MENU_SCALE_X (**(const float *const *)(MENU_SCALE + 2))
#define MENU_SCALE_Y (*(const float *)0x859524u)
#define RADAR_RANGE (*(const float *)0xBA8314u) /* metres from the middle to the edge */
#define RADAR_MIDDLE (*(const Flat *)0xBAA248u)
#define AREA (*(const int *)0xB72914u) /* 0: outdoors */
/* CSprite2d::Draw2DPolygon. The corners are in the order of a strip: the first two and the last two are opposite sides. */
#define DRAW_POLYGON ((void(__cdecl *)(float, float, float, float, float, float, float, float, const Colour *))0x7285B0u)
#define SET_STATE (*(int(__cdecl *const *)(int, int))(*(const uintptr_t *)0xC97B24u + 0x20)) /* RwRenderStateSet */
#endif

#define MOST_PLACES 1200
#define NAME_SIZE 32
#define ROOMS "AppRecipes.WalkInRooms.asi"
#define ROOM_MARGIN 0.3f /* metres around a room without an outline of its building, for the walls */

typedef struct {
    char name[NAME_SIZE];
    Flat middle, along; /* along: the direction of the width, 1 long */
    float half_width, half_depth;
} Place;

/* The corners of a convex shape in their order around it. A mark has 4, and clipping adds at most one for each side of the visible area. */
#define CHORDS 7 /* the rows in which we measure the visible area of the minimap */
#define MOST_CORNERS (4 + 2 * CHORDS)
typedef struct { Flat at[MOST_CORNERS]; int count; } Shape;

static Place g_places[MOST_PLACES];
static int g_count = -1; /* -1: not read yet */
static int g_on = 1;
static float g_size = 1.5f;
static Colour g_colour = {0, 150, 136, 115};
static char g_ini[MAX_PATH], g_log[MAX_PATH];

static void log_line(const char *format, ...) {
    va_list args;
    va_start(args, format);
    plugin_log_v(g_log, format, args);
    va_end(args);
}

static int limited(int value, int most) { return value < 0 ? 0 : value > most ? most : value; }

__declspec(dllexport) void AppRecipes_ReadSettings(void) {
    char text[64];
    int red, green, blue;
    g_on = (int)GetPrivateProfileIntA("Marks", "Enabled", 1, g_ini) != 0;
    GetPrivateProfileStringA("Marks", "Size", "1.5", text, sizeof text, g_ini);
    g_size = fminf(fmaxf((float)atof(text), 0.3f), 4);
    GetPrivateProfileStringA("Marks", "Strength", "0.45", text, sizeof text, g_ini);
    g_colour.alpha = (uint8_t)limited((int)(atof(text) * 255), 255);
    GetPrivateProfileStringA("Marks", "Colour", "0, 150, 136", text, sizeof text, g_ini);
    if (sscanf(text, "%d , %d , %d", &red, &green, &blue) == 3) {
        g_colour.red = (uint8_t)limited(red, 255);
        g_colour.green = (uint8_t)limited(green, 255);
        g_colour.blue = (uint8_t)limited(blue, 255);
    }
}

/* Read "x, y, direction in degrees, half width, half depth". */
static int read_outline(const char *text, float margin, Place *place) {
    float degrees, radians;
    if (sscanf(text, " %f , %f , %f , %f , %f", &place->middle.x, &place->middle.y, &degrees, &place->half_width, &place->half_depth) != 5) return 0;
    radians = degrees * 3.14159265f / 180;
    place->along = (Flat){cosf(radians), sinf(radians)};
    place->half_width += margin;
    place->half_depth += margin;
    return 1;
}

/* Read the places from the settings of Walk-in Rooms. The [Room] of a place has a comment with its name before it, and that of its cellar or
 * upper floor has none. */
static int read_places(const char *path) {
    char line[1024], name[NAME_SIZE] = "";
    int count = 0;
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    while (count < MOST_PLACES && fgets(line, sizeof line, f)) {
        if (line[0] == ';') sscanf(line, "; %31s", name);
        if (!name[0] || strncmp(line, "Space=", 6)) continue;
        if (read_outline(line + 6, ROOM_MARGIN, &g_places[count])) strcpy(g_places[count++].name, name);
        name[0] = 0;
    }
    fclose(f);
    return count;
}

/* Replace the room by the outline of the building for the places in the [Buildings] section. Returns their number. */
static int read_buildings(const char *path) {
    char line[256];
    int inside = 0, found = 0, next = 0;
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char *equals = strchr(line, '=');
        if (line[0] == '[') inside = !strncmp(line, "[Buildings]", 11);
        if (!inside || !equals || line[0] == ';') continue;
        *equals = 0;
        /* The section has the same order as the places, so we start after the last one that we found. */
        for (int k = 0; k < g_count; k++) {
            int i = (next + k) % g_count;
            Place building = g_places[i];
            if (strcmp(building.name, line)) continue;
            if (read_outline(equals + 1, 0, &building)) {
                g_places[i] = building;
                found++;
            }
            next = i + 1;
            break;
        }
    }
    fclose(f);
    return found;
}

static void find_places(void) {
    char path[MAX_PATH];
    HMODULE rooms = GetModuleHandleA(ROOMS);
    DWORD n = rooms ? GetModuleFileNameA(rooms, path, MAX_PATH) : 0;
    char *dot = n && n < MAX_PATH ? strrchr(path, '.') : NULL;
    g_count = 0;
    if (dot) {
        strcpy(dot, ".ini");
        g_count = read_places(path);
    }
    int outlines = read_buildings(g_ini);
    log_line("Marks for %d buildings, %d of them with their own outline and the others with that of the room.", g_count, outlines);
}

/* The corners of a mark in the world, clockwise from above. We make a side that is shorter than `shortest` metres that long. */
static Shape outline(const Place *place, float shortest) {
    float w = fmaxf(place->half_width, shortest / 2), d = fmaxf(place->half_depth, shortest / 2);
    Flat a = {place->along.x * w, place->along.y * w}, b = {-place->along.y * d, place->along.x * d}, m = place->middle;
    return (Shape){{{m.x - a.x - b.x, m.y - a.y - b.y}, {m.x - a.x + b.x, m.y - a.y + b.y}, {m.x + a.x + b.x, m.y + a.y + b.y}, {m.x + a.x - b.x, m.y + a.y - b.y}}, 4};
}

/* Cut off what is outside a convex area whose corners are in the direction from the x axis to the y axis. */
static void clip(Shape *shape, const Shape *area) {
    for (int i = 0; i < area->count && shape->count; i++) {
        Flat from = area->at[i], to = area->at[(i + 1) % area->count];
        Shape in = *shape;
        shape->count = 0;
        for (int k = 0; k < in.count; k++) {
            Flat p = in.at[k], q = in.at[(k + 1) % in.count];
            /* How far the two points are inside this side of the area. */
            float a = (to.x - from.x) * (p.y - from.y) - (to.y - from.y) * (p.x - from.x);
            float b = (to.x - from.x) * (q.y - from.y) - (to.y - from.y) * (q.x - from.x);
            if (a >= 0 && shape->count < MOST_CORNERS) shape->at[shape->count++] = p;
            if ((a >= 0) != (b >= 0) && shape->count < MOST_CORNERS) {
                float t = a / (a - b);
                shape->at[shape->count++] = (Flat){p.x + t * (q.x - p.x), p.y + t * (q.y - p.y)};
            }
        }
    }
}

/* Draw a shape in pixels, as polygons with four corners that have the first corner in common. */
static void fill(const Shape *shape) {
    const Flat *p = shape->at;
    for (int i = 1; i + 1 < shape->count; i += 2) {
        const Flat *last = &p[i + 2 < shape->count ? i + 2 : i + 1];
        DRAW_POLYGON(last->x, last->y, p[i + 1].x, p[i + 1].y, p[0].x, p[0].y, p[i].x, p[i].y, &g_colour);
    }
}

/* Set the same states as the game does before it draws its icons. */
static void prepare_drawing(void) {
    enum { DEPTH_TEST = 6, DEPTH_WRITE = 8, SOURCE_BLEND = 10, DESTINATION_BLEND = 11, FOG = 14, SOURCE_ALPHA = 5, INVERSE_SOURCE_ALPHA = 6 };
    SET_STATE(DEPTH_TEST, 0);
    SET_STATE(DEPTH_WRITE, 0);
    SET_STATE(FOG, 0);
    SET_STATE(SOURCE_BLEND, SOURCE_ALPHA);
    SET_STATE(DESTINATION_BLEND, INVERSE_SOURCE_ALPHA);
}

/* Whether a mark may be drawn at a point in radar space. We stay a little inside the area for icons, because it overlaps the frame of V HUD. */
#define FRAME 1.03f
static int on_minimap(Flat p) {
    Flat farther = {p.x * FRAME, p.y * FRAME};
    return LIMIT(&farther) <= 1;
}

/* The last point on the minimap on the way from a point on it in a direction. */
static Flat last_on_minimap(Flat from, float x, float y) {
    float inside = 0, outside = 4;
    for (int i = 0; i < 12; i++) {
        float middle = (inside + outside) / 2;
        if (on_minimap((Flat){from.x + x * middle, from.y + y * middle})) inside = middle;
        else outside = middle;
    }
    return (Flat){from.x + x * inside, from.y + y * inside};
}

/* Measure the visible area of the minimap in radar space, where the player is at 0, 0. It is a circle in the game and a rectangle with V HUD,
 * and it becomes narrower at the bottom while V HUD tilts the map, so we find its left and right end in several rows. */
static Shape minimap_area(void) {
    Shape area = {.count = 2 * CHORDS};
    float low = last_on_minimap((Flat){0, 0}, 0, -1).y, high = last_on_minimap((Flat){0, 0}, 0, 1).y;
    for (int i = 0; i < CHORDS; i++) {
        Flat middle = {0, low + (high - low) * (1 - cosf(3.14159265f * i / (CHORDS - 1))) / 2};
        area.at[i] = last_on_minimap(middle, 1, 0);
        area.at[2 * CHORDS - 1 - i] = last_on_minimap(middle, -1, 0);
    }
    return area;
}

static void log_first(const char *map, const Shape *shape) {
    log_line("The first mark on the %s starts at %.0f %.0f on a screen of %d x %d.", map, shape->at[0].x, shape->at[0].y, SCREEN_WIDTH, SCREEN_HEIGHT);
}

static int ready(void) {
    if (!g_on) return 0;
    if (g_count < 0) find_places();
    return g_count > 0;
}

static void draw_on_minimap(void) {
    static int told;
    if (AREA || !ready()) return;
    Shape area = {.count = 0};
    int drawn = 0;
    for (int i = 0; i < g_count; i++) {
        const Place *p = &g_places[i];
        /* The minimap can be wider than its range, so we leave out only what is much farther away. */
        const float reach = RADAR_RANGE * 2 + p->half_width + p->half_depth;
        if (fabsf(p->middle.x - RADAR_MIDDLE.x) > reach || fabsf(p->middle.y - RADAR_MIDDLE.y) > reach) continue;
        Shape shape = outline(p, 0);
        int whole = 1;
        for (int k = 0; k < shape.count; k++) {
            Flat world = shape.at[k];
            TO_RADAR(&shape.at[k], &world);
            whole &= on_minimap(shape.at[k]);
        }
        if (!whole) {
            if (!area.count) area = minimap_area();
            clip(&shape, &area);
        }
        if (shape.count < 3) continue;
        for (int k = 0; k < shape.count; k++) {
            Flat radar = shape.at[k];
            LIMIT(&radar); /* This also moves points on the minimap while V HUD tilts the map. */
            TO_SCREEN(&shape.at[k], &radar);
        }
        if (!drawn++) prepare_drawing();
        fill(&shape);
        if (!told++) log_first("minimap", &shape);
    }
}

/* From the world to a pixel on the pause map, as the game does for its icons. */
static Flat to_menu(Flat world) {
    Flat radar, screen;
    TO_RADAR(&radar, &world);
    TO_SCREEN(&screen, &radar);
    return (Flat){screen.x * (float)SCREEN_WIDTH * MENU_SCALE_X, screen.y * (float)SCREEN_HEIGHT * MENU_SCALE_Y};
}

static void draw_on_menu(void) {
    static int told;
    if (!ready()) return;
    const float far_away = 1e6f, width = (float)SCREEN_WIDTH, height = (float)SCREEN_HEIGHT;
    Flat low = {-far_away, -far_away}, high = {far_away, far_away};
    LIMIT_TO_MAP(&low.x, &low.y);
    LIMIT_TO_MAP(&high.x, &high.y);
    low = (Flat){fmaxf(low.x, 0), fmaxf(low.y, 0)};
    high = (Flat){fminf(high.x, width), fminf(high.y, height)};
    if (low.x >= high.x || low.y >= high.y) return;
    const Shape area = {{low, {high.x, low.y}, high, {low.x, high.y}}, 4};
    const float pixels = (to_menu((Flat){1000, 0}).x - to_menu((Flat){0, 0}).x) / 1000; /* for one metre */
    const float shortest = pixels > 0 ? fmaxf(height * 0.0022f * g_size, 2) / pixels : 0;
    int drawn = 0;
    for (int i = 0; i < g_count; i++) {
        Shape shape = outline(&g_places[i], shortest);
        for (int k = 0; k < shape.count; k++) shape.at[k] = to_menu(shape.at[k]);
        clip(&shape, &area);
        if (shape.count < 3) continue;
        if (!drawn++) prepare_drawing();
        fill(&shape);
        if (!told++) log_first("map of the menu", &shape);
    }
}

static Function g_process, g_draw_icons, g_draw_menu_icons;

static void __cdecl radar_hook(void) {
    draw_on_minimap();
    g_draw_icons();
}

static void __cdecl menu_hook(void) {
    draw_on_menu();
    g_draw_menu_icons();
}

#define CALL 0xE8
#define JUMP 0xE9
static void *replace_target(uint8_t *code, uint8_t kind, void *target) {
    DWORD protection;
    if (code[0] != kind || !VirtualProtect(code, 5, PAGE_EXECUTE_READWRITE, &protection)) return NULL;
    int32_t *offset = (int32_t *)(void *)(code + 1);
    void *old_target = code + 5 + *offset;
    *offset = (int32_t)((uint8_t *)target - (code + 5));
    VirtualProtect(code, 5, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), code, 5);
    return old_target;
}

/* Other mods change these places while they load, so we take them in the first frame of the game. */
static void __cdecl process_hook(void) {
    static int done;
    g_process();
    if (done) return;
    done = 1;
    if (RADAR_JUMP[-3] == 0x83 && RADAR_JUMP[-2] == 0xC4) /* add esp, before the jump */
        g_draw_icons = (Function)replace_target(RADAR_JUMP, JUMP, (void *)radar_hook);
    if (!g_draw_icons) log_line("The code of the radar is not what we expect, so there are no marks on the minimap.");
    if (MENU_SCALE[0] == 0xD8 && MENU_SCALE[1] == 0x0D) /* fmul with a value in memory */
        g_draw_menu_icons = (Function)replace_target(MENU_CALL, CALL, (void *)menu_hook);
    if (!g_draw_menu_icons) log_line("The code of the menu is not what we expect, so there are no marks on its map.");
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);
    DWORD n = GetModuleFileNameA(self, g_log, MAX_PATH);
    char *dot = strrchr(g_log, '.');
    if (!n || n >= MAX_PATH || !dot) return TRUE;
    strcpy(dot, ".ini");
    strcpy(g_ini, g_log);
    strcpy(dot, ".log");
    AppRecipes_ReadSettings();
    g_process = (Function)replace_target(GAME_PROCESS_CALL, CALL, (void *)process_hook);
    log_line("1.1.0 %s.", g_process ? "is on" : "is off, because this is not the game version that we expect");
    return TRUE;
}
