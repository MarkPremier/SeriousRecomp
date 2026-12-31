/* The weapon wheel's control: when it opens, what the stick and the mouse
 * choose, whose they are meanwhile, and what closes it. Time is the test's. */
#include "../src/host_platform.h"
#include <stdint.h>
static uint32_t now_ms = 100000;
static BOOL test_counter(LARGE_INTEGER *out) { out->QuadPart = (long long)now_ms * 1000; return TRUE; }
static BOOL test_frequency(LARGE_INTEGER *out) { out->QuadPart = 1000000; return TRUE; }
#define QueryPerformanceCounter test_counter
#define QueryPerformanceFrequency test_frequency
#include "../src/pc_wheel.c"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
#define PLAYER  0x20000u
#define WEAPONS 0x30000u

ptrdiff_t g_xbox_mem_offset;
static int option, single = 1, black, pad_x, pad_y, mouse_x, mouse_y, kept_button = -1, kept_stick;
static uint32_t shown_vertices, kept_ms;
static int loads;
int pc_settings_weapon_wheel(void) { return option; }
uint32_t pc_cheats_local_player(void) { return single ? PLAYER : 0; }
uint32_t pc_cheats_weapons(uint32_t player) { CHECK(player == PLAYER); return WEAPONS; }
void usb_gamepad_keep(int button, int stick, uint32_t ms) { kept_button = button; kept_stick = stick; kept_ms = ms; }
int usb_gamepad_kept(int *x, int *y) { *x = pad_x; *y = pad_y; return black; }
void nv2a_gpu_overlay_image(const uint32_t *bgra, uint32_t w, uint32_t h) { CHECK(bgra && w == WHEEL_ATLAS_WIDTH && h == WHEEL_ATLAS_HEIGHT); }
void nv2a_gpu_overlay(const float *v, uint32_t count, uint32_t ms, float backdrop) { (void)v; (void)ms; (void)backdrop; shown_vertices = count; }
int xbox_FramebufferMouseDelta(int *dx, int *dy) { *dx = mouse_x; *dy = mouse_y; mouse_x = mouse_y = 0; return *dx || *dy; }
GroFile *gro_open(const char *path) { CHECK(strstr(path, "Main.gro")); return (GroFile *)1; }
void gro_close(GroFile *gro) { (void)gro; }
int gro_read(void *gro, const char *name, uint8_t **data, size_t *size) { (void)gro; (void)name; (void)data; (void)size; return 0; }
int weapon_wheel_load(uint32_t *atlas, WheelRead read, void *context, uint32_t *drawn)
{
    static uint8_t font[24 + 8 + 256 * 16];
    int i;
    (void)read; (void)context;
    memcpy(font, "FONN", 4); memcpy(font + 16, "DFNM", 4); font[24] = 34; font[28] = 42;
    for (i = 0; i < 256; i++) font[32 + i * 16 + 12] = 20;
    *drawn = 0;
    ++loads;
    return weapon_wheel_font(atlas, font, sizeof font);
}

static void step(uint32_t ms) { now_ms += ms; pc_wheel_update(0, 1); }
static void point(float x, float y) { pad_x = (int)(x * 32767); pad_y = (int)(y * 32767); }
static void rest(void) { black = 0; point(0, 0); mouse_x = mouse_y = 0; step(400); step(400); pc_wheel_choice(); }

int main(void)
{
    WheelWeapon list[WHEEL_MAX];
    int hand, i, dx, dy;
    g_xbox_mem_offset = (ptrdiff_t)calloc(1, 0x40000);
    CHECK(g_xbox_mem_offset);
    WORD(PLAYER + PLAYER_FLAGS) = 8;
    FLOAT(PLAYER + PLAYER_HEALTH) = 100;
    WORD(WEAPONS + WEAPONS_OWNED) = 0x1 | 0x2 | 0x8 | 0x10;     /* knife, colt, shotguns */
    WORD(WEAPONS + WEAPON_NOW) = WORD(WEAPONS + WEAPON_WANTED) = 2;
    WORD(WEAPONS + 0x308) = 1;                                   /* a shell: not enough for the double one */

    /* Off: nothing is read, drawn or kept from the game. */
    pc_wheel_start("somewhere");
    black = 1; mouse_x = 5;
    step(10); pc_wheel_update(1, 1);
    pc_wheel_look(&dx, &dy);
    CHECK(kept_button == -1 && !shown_vertices && !loads && dx == 5 && !pc_wheel_choice());
    option = 1; black = 0;
    for (i = 0; i < 500 && !InterlockedCompareExchange(&s_ready, 0, 0); i++) { pc_wheel_update(0, 1); Sleep(10); }
    CHECK(loads == 1);

    CHECK(list_weapons(WEAPONS, list, &hand) == 4 && hand == 1);
    CHECK(list[0].id == 1 && list[1].id == 2 && list[2].id == 4 && list[3].id == 5);
    CHECK(!*list[0].ammo && !strcmp(list[2].ammo, "1") && list[2].usable && !list[3].usable);
    WORD(WEAPONS + WEAPONS_OWNED) = 0x7FFF;
    CHECK(list_weapons(WEAPONS, list, &hand) == 15 && list[1].id == 10 && hand == 2 && list[11].id == 13 && !list[14].usable);
    WORD(WEAPONS + WEAPONS_OWNED) = 0x1B;

    /* The stick: right is the colt's place round to the left's empty shotgun. */
    rest();
    CHECK(kept_button == WHEEL_BUTTON && !kept_stick && kept_ms == KEEP_MS && !shown_vertices);
    black = 1; step(16);
    CHECK(shown_vertices && kept_stick);
    step(50); point(0, -1); step(16); black = 0; step(16);
    CHECK(!shown_vertices && kept_stick && pc_wheel_choice() == 4 && !pc_wheel_choice());   /* asked for once */
    step(16); CHECK(kept_stick);                                 /* still pushed: not the view's yet */
    point(0, 0); step(16); CHECK(!kept_stick);
    black = 1; step(16); point(1, 0); step(50); black = 0; step(16); CHECK(!pc_wheel_choice());    /* in hand already */
    rest(); black = 1; step(16); point(-1, 0); step(50); black = 0; step(16); CHECK(!pc_wheel_choice()); /* no ammunition */
    rest(); black = 1; step(16); step(50); black = 0; step(16); CHECK(!pc_wheel_choice());                /* pointed nowhere */

    /* A stick that was turning the view: a tap chooses nothing, holding does. */
    rest(); point(0, -1); black = 1; step(16); step(100); black = 0; step(16); CHECK(!pc_wheel_choice());
    rest(); point(0, -1); black = 1; step(16); step(300); black = 0; step(16); CHECK(pc_wheel_choice() == 4);
    step(16); CHECK(kept_stick); step(200); CHECK(!kept_stick);   /* given back though never at rest */

    /* The key and the mouse; what it moved before is still the view's. */
    rest(); mouse_x = 30; mouse_y = 300; pc_wheel_update(1, 1);
    pc_wheel_look(&dx, &dy); CHECK(dx == 30 && dy == 300);
    mouse_y = 100; now_ms += 16; pc_wheel_update(1, 1);
    mouse_x = 3; pc_wheel_look(&dx, &dy); CHECK(!dx && !dy && mouse_x == 3);
    now_ms += 16; pc_wheel_update(0, 1); CHECK(pc_wheel_choice() == 4);
    mouse_x = 7; pc_wheel_look(&dx, &dy); CHECK(dx == 7);

    /* A choice nobody took in time is off. */
    rest(); black = 1; step(16); point(0, -1); step(50); black = 0; step(16); step(1100); CHECK(!pc_wheel_choice());

    /* A menu closes it with nothing chosen, and it is not open again at once. */
    rest(); black = 1; step(16); point(0, -1); step(50); CHECK(shown_vertices);
    pc_wheel_update(0, 0); CHECK(!shown_vertices && !pc_wheel_choice());
    step(16); CHECK(!shown_vertices); step(400); CHECK(shown_vertices);
    /* So do a scripted view, death, being walked, a second player, and the option. */
    {
        static const struct { uint32_t at, value; } states[] = {
            {PLAYER_CAMERA, 0x1000}, {PLAYER_FLAGS, 0}, {PLAYER_HEALTH, 0}, {PLAYER_MARKER, 0x1000}, {PLAYER_STATE, 0x1000}};
        for (i = 0; i < (int)(sizeof states / sizeof *states); i++) {
            const uint32_t before = WORD(PLAYER + states[i].at);
            rest(); black = 1; step(16); point(0, -1); step(50); CHECK(shown_vertices);
            WORD(PLAYER + states[i].at) = states[i].value;
            kept_button = -1;
            step(16); CHECK(!shown_vertices && !pc_wheel_choice() && kept_button == -1);
            WORD(PLAYER + states[i].at) = before;
        }
    }
    rest(); black = 1; step(16); CHECK(shown_vertices); single = 0; step(16); CHECK(!shown_vertices); single = 1;
    rest(); black = 1; step(16); CHECK(shown_vertices); option = 0; step(16); CHECK(!shown_vertices); option = 1;
    /* A weapon gone while it is pointed to. */
    rest(); black = 1; step(16); point(0, -1); step(50); WORD(WEAPONS + WEAPONS_OWNED) = 0x3; point(0, 0); black = 0; step(16);
    CHECK(!pc_wheel_choice());
    puts("Weapon wheel: opening, pointing, choosing, giving back and closing passed");
    return 0;
}
