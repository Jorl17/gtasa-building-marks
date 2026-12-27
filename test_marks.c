/* Tests the marks with stand-ins for the maps of the game: a minimap that turns, as a circle and as a rectangle, and the map of the menu.
 *     test_marks.exe <settings of Walk-in Rooms> <AppRecipes.BuildingMarks.ini> */
#include <windows.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct { float x, y; } TestFlat;
typedef struct { TestFlat at[4]; } TestPolygon;
enum { WIDTH = 3840, HEIGHT = 2160, MOST_POLYGONS = 20000 };
static float g_range = 180, g_cos = 1, g_sin = 0, g_menu_zoom = 1000, g_scale_x = 1 / 853.3333f;
static TestFlat g_middle, g_menu_origin = {426.667f, 224};
static int g_area, g_round, g_on_menu, g_drawn, g_states;
static TestPolygon g_polygons[MOST_POLYGONS];
static uint8_t g_game_code[8], g_radar_code[16], g_menu_code[8], g_scale_code[8];
#define MARKS_TEST
#define GAME_PROCESS_CALL g_game_code
#define RADAR_JUMP (g_radar_code + 3)
#define MENU_CALL g_menu_code
#define MENU_SCALE g_scale_code
#define TO_RADAR(out, in) test_to_radar(out, in)
#define LIMIT(p) test_limit(p)
#define TO_SCREEN(out, in) test_to_screen(out, in)
#define LIMIT_TO_MAP(x, y) test_limit_to_map(x, y)
#define SCREEN_WIDTH WIDTH
#define SCREEN_HEIGHT HEIGHT
#define MENU_SCALE_X g_scale_x
#define MENU_SCALE_Y (1 / 448.0f)
#define RADAR_RANGE g_range
#define RADAR_MIDDLE g_middle
#define AREA g_area
#define DRAW_POLYGON(x1, y1, x2, y2, x3, y3, x4, y4, colour) test_draw((TestPolygon){{{x1, y1}, {x2, y2}, {x3, y3}, {x4, y4}}}, colour)
#define SET_STATE(state, value) test_state(state, value)

/* The rectangle of the minimap in radar space. It is not in the middle, because more of the way ahead is visible. */
static const float LEFT = -1.4f, RIGHT = 1.4f, BELOW = -0.7f, ABOVE = 1.3f;

static void test_to_radar(void *out, const void *in) {
    const float *p = in;
    float x = p[0] - g_middle.x, y = p[1] - g_middle.y, *o = out;
    if (g_on_menu) { o[0] = p[0] / 3000; o[1] = p[1] / 3000; return; }
    o[0] = (g_sin * y + g_cos * x) / g_range;
    o[1] = (g_cos * y - g_sin * x) / g_range;
}
static float test_limit(void *p) {
    float *v = p, d = hypotf(v[0], v[1]), x = fminf(fmaxf(v[0], LEFT), RIGHT), y = fminf(fmaxf(v[1], BELOW), ABOVE);
    if (g_round) {
        if (d > 1) { v[0] /= d; v[1] /= d; }
        return d;
    }
    if (x == v[0] && y == v[1]) return 0.99f;
    v[0] = x;
    v[1] = y;
    return 1.1f;
}
static void test_to_screen(void *out, const void *in) {
    const float *p = in;
    float *o = out;
    o[0] = g_on_menu ? g_menu_origin.x + p[0] * g_menu_zoom : 400 + p[0] * 200;
    o[1] = g_on_menu ? g_menu_origin.y - p[1] * g_menu_zoom : 1900 - p[1] * 200;
}
static void test_limit_to_map(float *x, float *y) {
    const float px = WIDTH * g_scale_x, py = HEIGHT / 448.0f;
    *x = fminf(fmaxf(*x, (g_menu_origin.x - g_menu_zoom) * px), (g_menu_origin.x + g_menu_zoom) * px);
    *y = fminf(fmaxf(*y, (g_menu_origin.y - g_menu_zoom) * py), (g_menu_origin.y + g_menu_zoom) * py);
}
static void test_draw(TestPolygon p, const void *colour) {
    (void)colour;
    if (g_drawn < MOST_POLYGONS) g_polygons[g_drawn] = p;
    g_drawn++;
}
static int test_state(int state, int value) { (void)state; (void)value; g_states++; return 1; }
#include "building_marks.c"

static int failed;
static void check(int ok, const char *what) { printf("%s  %s\n", ok ? "ok    " : "FAILED", what); failed += !ok; }
static int near_to(float a, float b, float most) { return fabsf(a - b) <= most; }

/* The area of a polygon of the game with its corners in the order of a strip. It is negative when they go the other way around. */
static float area_of(const TestPolygon *p) {
    static const int around[] = {2, 3, 1, 0};
    float sum = 0;
    for (int i = 0; i < 4; i++) {
        TestFlat a = p->at[around[i]], b = p->at[around[(i + 1) % 4]];
        sum += a.x * b.y - b.x * a.y;
    }
    return sum / 2;
}
static float drawn_area(void) {
    float sum = 0;
    for (int i = 0; i < g_drawn; i++) sum += area_of(&g_polygons[i]);
    return sum;
}
static int all_inside(float left, float top, float right, float bottom) {
    for (int i = 0; i < g_drawn; i++)
        for (int k = 0; k < 4; k++) {
            TestFlat p = g_polygons[i].at[k];
            if (!(p.x >= left - 0.1f && p.x <= right + 0.1f && p.y >= top - 0.1f && p.y <= bottom + 0.1f)) return 0;
        }
    return 1;
}
static int has_corner(float x, float y) {
    for (int i = 0; i < g_drawn; i++)
        for (int k = 0; k < 4; k++)
            if (near_to(g_polygons[i].at[k].x, x, 0.1f) && near_to(g_polygons[i].at[k].y, y, 0.1f)) return 1;
    return 0;
}
static void minimap(void) { g_on_menu = 0; g_drawn = 0; draw_on_minimap(); }
static void menu(float zoom, float x, float y) {
    g_menu_zoom = zoom;
    g_menu_origin = (TestFlat){x, y};
    g_on_menu = 1;
    g_drawn = 0;
    draw_on_menu();
}
/* One building of 40 x 20 metres. */
static void one_building(float x, float y, float degrees) {
    char text[100];
    g_count = 1;
    snprintf(text, sizeof text, "%f, %f, %f, 20, 10", x, y, degrees);
    read_outline(text, 0, &g_places[0]);
}
static void turn_map(float degrees) { g_cos = cosf(degrees * 3.14159265f / 180); g_sin = sinf(degrees * 3.14159265f / 180); }
static double milliseconds(void) {
    LARGE_INTEGER now, second;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&second);
    return 1000.0 * (double)now.QuadPart / (double)second.QuadPart;
}
static void temporary(char *path, const char *name) {
    GetTempPathA(MAX_PATH - 40, path);
    strcat(path, name);
    DeleteFileA(path);
}

static void test_reading(const char *rooms, const char *marks) {
    temporary(g_ini, "marks_test.ini");
    AppRecipes_ReadSettings();
    check(g_on && g_colour.alpha > 100 && g_colour.alpha < 130, "without settings the marks are on and faint");
    double start = milliseconds();
    g_count = read_places(rooms);
    int twice = 0, room_only = read_buildings(g_ini) == 0;
    for (int i = 0; i < g_count; i++)
        for (int k = 0; k < i; k++) twice += !strcmp(g_places[i].name, g_places[k].name);
    const Place *shop = g_places;
    while (shop < g_places + g_count && strcmp(shop->name, "AmmuAngelPine")) shop++;
    room_only &= shop < g_places + g_count && fabsf(shop->half_width - 7.81f - ROOM_MARGIN) < 0.05f;
    int outlines = read_buildings(marks), sensible = 1;
    printf("        %d places, %d outlines of buildings, read in %.2f ms\n", g_count, outlines, milliseconds() - start);
    check(g_count > 0 && !twice, "every place has one mark");
    check(room_only, "without the outlines a mark is as large as the room");
    for (int i = 0; i < g_count; i++) sensible &= g_places[i].half_width > 0.5f && g_places[i].half_width < 65 && g_places[i].half_depth > 0.5f && g_places[i].half_depth < 65;
    check(outlines > 50, "the add-on reads the outlines that footprints.py wrote");
    check(sensible, "every outline has a sensible size");
}

/* Files for the most places, with as many other lines for each place as the settings of Walk-in Rooms have. */
static void test_reading_time(void) {
    char rooms[MAX_PATH], marks[MAX_PATH];
    temporary(rooms, "marks_rooms.ini");
    temporary(marks, "marks_buildings.ini");
    FILE *r = fopen(rooms, "w"), *m = fopen(marks, "w");
    if (!r || !m) { check(0, "we can write files for the test"); return; }
    fprintf(m, "[Marks]\nEnabled = 1\n\n[Buildings]\n");
    for (int i = 0; i < MOST_PLACES; i++) {
        fprintf(r, "; Place%d\n[Room%d]\nSpace=%d, 20, 30, 5, 6, 0, 4\n", i, i + 1, i);
        for (int k = 0; k < 24; k++) fprintf(r, "Opening=-1408.80, -297.76, -0.7569, -0.6535, 0.92\n");
        fprintf(m, "Place%d=%d, 21, 30, 7, 8\n", i, i);
    }
    fclose(r);
    fclose(m);
    double start = milliseconds();
    g_count = read_places(rooms);
    int outlines = read_buildings(marks);
    double took = milliseconds() - start;
    printf("        %d places read in %.2f ms\n", g_count, took);
    check(g_count == MOST_PLACES && outlines == MOST_PLACES && g_places[1199].middle.y == 21, "the most places are read, each with its outline");
    check(took < 50, "reading them is quick");
    g_middle = (TestFlat){600, 20};
    start = milliseconds();
    for (int i = 0; i < 100; i++) minimap();
    printf("        a frame with %d marks on the minimap takes %.3f ms of our own code\n", g_drawn, (milliseconds() - start) / 100);
    start = milliseconds();
    for (int i = 0; i < 100; i++) menu(600, 426.667f, 224);
    printf("        a frame with %d marks on the map of the menu takes %.3f ms of our own code\n", g_drawn, (milliseconds() - start) / 100);
    DeleteFileA(rooms);
    DeleteFileA(marks);
}

static void test_shape(void) {
    float pixels = 200 / g_range;
    g_middle = (TestFlat){100, 50};
    turn_map(0);
    one_building(100, 50, 0);
    minimap();
    check(g_drawn == 1 && near_to(drawn_area(), 800 * pixels * pixels, 1), "a mark covers the area of its building once");
    check(has_corner(400 - 20 * pixels, 1900 - 10 * pixels) && has_corner(400 + 20 * pixels, 1900 + 10 * pixels), "it has the corners of the building");
    one_building(100, 50, 90);
    minimap();
    check(has_corner(400 - 10 * pixels, 1900 - 20 * pixels) && has_corner(400 + 10 * pixels, 1900 + 20 * pixels), "it is turned as the building is");
    one_building(100, 50, 30);
    turn_map(30);
    minimap();
    check(has_corner(400 - 20 * pixels, 1900 - 10 * pixels) && has_corner(400 + 20 * pixels, 1900 + 10 * pixels), "it turns with the map");
    check(g_states > 0, "the states for drawing are set");
}

static void test_clipping(void) {
    const float left = 400 + LEFT * 200, right = 400 + RIGHT * 200, top = 1900 - ABOVE * 200, bottom = 1900 - BELOW * 200, pixels = 200 / g_range;
    g_middle = (TestFlat){0, 0};
    turn_map(0);
    one_building(RIGHT / FRAME * g_range, 0, 0);
    minimap();
    check(near_to(drawn_area(), 400 * pixels * pixels, 5), "half of a building on the edge of the minimap is visible");
    one_building(RIGHT / FRAME * g_range, ABOVE / FRAME * g_range, 0);
    minimap();
    check(near_to(drawn_area(), 200 * pixels * pixels, 5), "a quarter of one in the corner");
    one_building(RIGHT * g_range + 21, 0, 0);
    minimap();
    check(!g_drawn, "nothing of one beside the minimap");
    int inside = 1, forward = 1;
    for (int i = 0; i < 20000; i++) {
        one_building((float)(rand() % 700 - 350), (float)(rand() % 700 - 350), (float)(rand() % 360));
        turn_map((float)(rand() % 360));
        minimap();
        inside &= all_inside(left, top, right, bottom);
        forward &= !g_drawn || drawn_area() > -1; /* pixels, for rounding */
    }
    check(inside, "nothing is drawn over the frame of a minimap that is a rectangle");
    check(forward, "all polygons go the same way around as the rectangles of the game");
    g_range = 5;
    one_building(0, 0, 0);
    turn_map(0);
    minimap();
    check(near_to(drawn_area(), (right - left) * (bottom - top) / FRAME / FRAME, 700), "a building larger than the minimap fills it");
    g_range = 180;
    g_round = 1;
    inside = 1;
    for (int i = 0; i < 20000; i++) {
        one_building((float)(rand() % 500 - 250), (float)(rand() % 500 - 250), (float)(rand() % 360));
        minimap();
        for (int n = 0; n < g_drawn; n++)
            for (int k = 0; k < 4; k++) inside &= hypotf(g_polygons[n].at[k].x - 400, g_polygons[n].at[k].y - 1900) < 200.1f;
    }
    check(inside, "nothing is outside a round minimap");
    g_round = 0;
}

static void test_menu(void) {
    const float zooms[] = {300, 600, 1100};
    int right = 1;
    for (int i = 0; i < 3; i++) {
        float x = 426.667f - zooms[i] / 10, y = 224 + zooms[i] / 10;
        float across = 20 * zooms[i] / 3000 * WIDTH * g_scale_x, down = 10 * zooms[i] / 3000 * HEIGHT / 448;
        one_building(300, 300, 0);
        menu(zooms[i], x, y);
        float at_x = (x + zooms[i] / 10) * WIDTH * g_scale_x, at_y = (y - zooms[i] / 10) * HEIGHT / 448;
        right &= has_corner(at_x - across, at_y - down) && has_corner(at_x + across, at_y + down);
    }
    check(right, "on the map of the menu the mark is on its building at every zoom");
    g_area = 3;
    menu(600, 426.667f, 224);
    check(g_drawn == 1, "also while the player is in a closed interior");
    g_area = 0;
    menu(140, 426.667f, 224);
    check(g_drawn == 1 && near_to(drawn_area(), 9 * 7.128f, 0.5f), "zoomed out, a side of a mark has at least the size of the settings");
    one_building(3000, 0, 0);
    menu(140, 426.667f, 224);
    check(all_inside(0, 0, (426.667f + 140) * WIDTH * g_scale_x, HEIGHT) && g_drawn == 1, "nothing is outside the map");
    one_building(0, 0, 45);
    menu(1100, 0, 0);
    check(g_drawn >= 1 && all_inside(0, 0, WIDTH, HEIGHT), "nothing is outside the screen");
    menu(1100, -500, 224);
    check(!g_drawn, "a building beside the screen is not drawn");
}

static void test_switches(void) {
    one_building(0, 0, 0);
    g_middle = (TestFlat){0, 0};
    g_area = 3;
    minimap();
    check(!g_drawn, "no mark on the minimap in a closed interior");
    g_area = 0;
    WritePrivateProfileStringA("Marks", "Enabled", "0", g_ini);
    AppRecipes_ReadSettings();
    minimap();
    int drawn = g_drawn;
    menu(600, 426.667f, 224);
    check(!drawn && !g_drawn, "the switch turns off the marks on both maps");
    WritePrivateProfileStringA("Marks", "Enabled", "1", g_ini);
    AppRecipes_ReadSettings();
    minimap();
    check(g_drawn > 0, "and on again");
    DeleteFileA(g_ini);
}

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    test_reading(argv[1], argv[2]);
    test_reading_time();
    test_shape();
    test_clipping();
    test_menu();
    test_switches();
    printf("%d failed\n", failed);
    return failed != 0;
}
