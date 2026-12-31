/* The weapon wheel's control (pc_wheel.h).
 *
 * Holding Black -- the left bumper; the game's layouts 1 to 3 give it only
 * what a stick's button does too, the fourth a favourite weapon -- or the
 * wheel's key shows the weapons owned in a ring, in the order Next weapon
 * goes, with their ammunition; the right stick or the mouse points to one, and
 * letting go switches to it. The game runs on, but the stick and the mouse are
 * the wheel's, so the view stays put, and Black never reaches the game in play
 * while the option is on. Weapons without ammunition are faint and not
 * switched to; ones not owned are left out. Single player.
 *
 * A menu, a page or a scripted view coming up closes it with nothing chosen;
 * for anything else the toolkit gives the button, the stick and the picture
 * back by itself soon after the last request.
 *
 * A stick already pushed as the wheel opens was turning the view: it points
 * to nothing until it has moved, or has been held a moment, so a tap of the
 * bumper while turning switches nothing.
 *
 * The switch is the game's own: a tick's action has room for a weapon's
 * number, which the PC game's number keys set and nothing on the Xbox does
 * (pc_controls_action_buttons). The player hands it to the weapons as
 * Next weapon is, so a shot or a switch under way ends first, as there. */
#include "host_platform.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gro_files.h"
#include "pc_cheats.h"
#include "pc_settings.h"
#include "pc_wheel.h"
#include "weapon_wheel.h"

extern ptrdiff_t g_xbox_mem_offset;
extern void usb_gamepad_keep(int button, int stick, uint32_t milliseconds);
extern int usb_gamepad_kept(int *x, int *y);
extern void nv2a_gpu_overlay_image(const uint32_t *bgra, uint32_t width, uint32_t height);
extern void nv2a_gpu_overlay(const float *vertices, uint32_t count, uint32_t milliseconds, float backdrop);
extern int xbox_FramebufferMouseDelta(int *dx, int *dy);
#define WORD(a)  (*(uint32_t *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(a)))
#define FLOAT(a) (*(float *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(a)))

#define WHEEL_BUTTON 4                    /* Black */
#define KEEP_MS    200                    /* past the last update */
#define SHOW_MS    250
#define WAIT_MS    1000                   /* a choice for the next tick */
#define FADE_MS    90
#define LIFT_MS    70
#define SETTLE_MS  150
#define TURNING_MS 250
#define AWAY_MS    300                    /* a menu coming up or going: not at once open again */
#define MOUSE_REACH 160.0f                /* mouse counts from the middle to the edge */

/* The player. */
#define PLAYER_FLAGS   0x10u              /* bit 3: alive */
#define PLAYER_HEALTH  0xE8u
#define PLAYER_STATE   0x38Cu             /* bit 12: takes no buttons (its virtual function at +0x110) */
#define PLAYER_CAMERA  0x3F0u             /* a scripted view */
#define PLAYER_MARKER  0x1074u            /* walked by the level */
/* Its weapons. */
#define WEAPON_NOW     0x114u
#define WEAPON_WANTED  0x118u
#define WEAPONS_OWNED  0x120u             /* bit 0: number 1 */

/* By number: where its ammunition is counted, and how much a shot takes, as
 * the game's own test of what can be switched to has it (0xCA520). */
static const struct { uint16_t count; uint8_t least; } k_ammo[WHEEL_MAX + 1] = {
    {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0x308, 1}, {0x308, 2}, {0x300, 1}, {0x300, 1}, {0x310, 1}, {0x318, 1},
    {0, 0}, {0x320, 1}, {0x328, 1}, {0x338, 1}, {0x330, 1}, {0x340, 1},
};
/* The order Next weapon goes (0x3B02DC). */
static const uint8_t k_order[WHEEL_MAX] = {1, 10, 2, 3, 4, 5, 6, 7, 8, 9, 11, 13, 12, 14, 15};

static char s_archive[MAX_PATH + 16];
static volatile LONG s_ready;             /* the picture's parts are made */
static int s_loading;
static struct {
    int open, chosen_id;                  /* the weapon pointed to, by number: the list can change meanwhile */
    int settling;                         /* closed with the stick still pushed */
    int turning;                          /* opened with the stick already pushed, to (turn_x, turn_y) */
    float turn_x, turn_y, mouse_x, mouse_y;
    int look_x, look_y;                   /* the mouse's movement before it opened: the view's */
    volatile LONG choice;
    uint32_t opened, closed, lifted, away;
    int was_away;
} s_wheel;

static uint32_t milliseconds(void)
{
    static LARGE_INTEGER frequency;
    LARGE_INTEGER now;
    if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&now);
    return (uint32_t)(now.QuadPart / (frequency.QuadPart / 1000));
}

static DWORD WINAPI load_pictures(LPVOID unused)
{
    uint32_t *atlas = (uint32_t *)calloc(WHEEL_ATLAS_WIDTH * WHEEL_ATLAS_HEIGHT, 4), drawn = 0;
    GroFile *gro = gro_open(s_archive);
    (void)unused;
    if (atlas && gro && weapon_wheel_load(atlas, gro_read, gro, &drawn)) {
        nv2a_gpu_overlay_image(atlas, WHEEL_ATLAS_WIDTH, WHEEL_ATLAS_HEIGHT);
        fprintf(stderr, "[WHEEL] weapon wheel ready%s\n",
                drawn == (2u << WHEEL_MAX) - 2 ? "" : "; some weapons have no picture and are shown by name");
        InterlockedExchange(&s_ready, 1);
    } else fprintf(stderr, "[WHEEL] the game's font is not as expected in %s; no weapon wheel\n", s_archive);
    gro_close(gro);
    free(atlas);
    return 0;
}

/* Whether there is a wheel to show; the first time, its pictures are begun. */
static int prepared(void)
{
    if (!pc_settings_weapon_wheel() || !*s_archive) return 0;
    if (!s_loading) {
        HANDLE thread = CreateThread(NULL, 0, load_pictures, NULL, 0, NULL);
        s_loading = 1;
        if (thread) CloseHandle(thread);
    }
    if (!InterlockedCompareExchange(&s_ready, 0, 0)) return 0;
    if (s_loading == 1) nv2a_gpu_overlay(NULL, 0, 0, 0);     /* what it needs is made now, not at the first look */
    s_loading = 2;
    return 1;
}

void pc_wheel_start(const char *game_dir)
{
    snprintf(s_archive, sizeof s_archive, "%s" HOST_SEPARATOR "Main.gro", game_dir);
    prepared();
}

static void drop(void)
{
    if (s_wheel.open) nv2a_gpu_overlay(NULL, 0, 0, 0);
    s_wheel.open = s_wheel.settling = s_wheel.choice = 0;
}

/* Alive, and neither held nor watched by the level. */
static int hands_free(uint32_t player)
{
    return player && (WORD(player + PLAYER_FLAGS) & 8) && FLOAT(player + PLAYER_HEALTH) > 0 &&
           !(WORD(player + PLAYER_STATE) & 0x1000) && !WORD(player + PLAYER_CAMERA) && !WORD(player + PLAYER_MARKER);
}

/* The weapons owned, in order; the one in hand, or on its way there, always. */
static int list_weapons(uint32_t weapons, WheelWeapon *list, int *in_hand)
{
    const uint32_t owned = WORD(weapons + WEAPONS_OWNED);
    uint32_t hand = WORD(weapons + WEAPON_WANTED);
    int i, count = 0;
    if (hand < 1 || hand > WHEEL_MAX) hand = WORD(weapons + WEAPON_NOW);
    *in_hand = -1;
    for (i = 0; i < WHEEL_MAX; i++) {
        const uint32_t id = k_order[i];
        WheelWeapon *weapon = &list[count];
        if (!(owned >> (id - 1) & 1)) continue;
        weapon->id = (int)id;
        weapon->usable = 1;
        *weapon->ammo = 0;
        if (k_ammo[id].count) {
            const int left = (int)WORD(weapons + k_ammo[id].count);
            weapon->usable = left >= k_ammo[id].least;
            snprintf(weapon->ammo, sizeof weapon->ammo, "%d", left);
        }
        if (id == hand) *in_hand = count;
        count++;
    }
    return count;
}

/* Whether the stick still turns the view it was turning as the wheel opened. */
static int turning(float x, float y, uint32_t now)
{
    const float along = x * s_wheel.turn_x + y * s_wheel.turn_y, across = x * s_wheel.turn_y - y * s_wheel.turn_x;
    if (x * x + y * y < 0.25f || now - s_wheel.opened > TURNING_MS || along <= 0 ||
            across * across > 0.33f * along * along) s_wheel.turning = 0;     /* let go, held, or 30 degrees on */
    return s_wheel.turning;
}

/* The mouse's pointer in the wheel: at most 1 from its middle, up positive. */
static void point_with_mouse(void)
{
    int dx = 0, dy = 0;
    float length;
    xbox_FramebufferMouseDelta(&dx, &dy);
    s_wheel.mouse_x += (float)dx / MOUSE_REACH;
    s_wheel.mouse_y -= (float)dy / MOUSE_REACH;
    length = sqrtf(s_wheel.mouse_x * s_wheel.mouse_x + s_wheel.mouse_y * s_wheel.mouse_y);
    if (length > 1) { s_wheel.mouse_x /= length; s_wheel.mouse_y /= length; }
}

void pc_wheel_update(int key, int play)
{
    static float vertices[WHEEL_VERTICES * WHEEL_FLOATS];
    WheelWeapon list[WHEEL_MAX];
    const uint32_t now = milliseconds();
    uint32_t player = 0, weapons = 0;
    int count, chosen = -1, in_hand, held, stick_x = 0, stick_y = 0, i, before;
    float x, y, shown;

    if (!prepared()) { drop(); return; }
    if (play) player = pc_cheats_local_player();
    if (hands_free(player)) weapons = pc_cheats_weapons(player);
    if (!weapons) {
        drop();
        s_wheel.away = now;
        s_wheel.was_away = 1;
        return;
    }
    held = usb_gamepad_kept(&stick_x, &stick_y) | key;
    x = (float)stick_x / 32767.0f;
    y = (float)stick_y / 32767.0f;
    if (s_wheel.was_away && now - s_wheel.away < AWAY_MS) held = 0;
    else s_wheel.was_away = 0;
    count = list_weapons(weapons, list, &in_hand);
    if (!count) held = 0;
    if (held) {
        if (!s_wheel.open) {
            int dx = 0, dy = 0;
            s_wheel.opened = now;
            s_wheel.chosen_id = s_wheel.choice = 0;
            s_wheel.turn_x = x;
            s_wheel.turn_y = y;
            s_wheel.turning = 1;
            s_wheel.mouse_x = s_wheel.mouse_y = 0;
            xbox_FramebufferMouseDelta(&dx, &dy);
            s_wheel.look_x += dx;
            s_wheel.look_y += dy;
        }
        point_with_mouse();
        for (i = 0; i < count; i++) if (list[i].id == s_wheel.chosen_id) chosen = i;
        if (turning(x, y, now) || x * x + y * y < 0.25f) { x = s_wheel.mouse_x; y = s_wheel.mouse_y; }
        chosen = weapon_wheel_pick(count, chosen, x, y);
        before = s_wheel.chosen_id;
        s_wheel.chosen_id = chosen >= 0 ? list[chosen].id : 0;
        if (s_wheel.chosen_id != before) s_wheel.lifted = now;
        shown = (float)(now - s_wheel.opened) / FADE_MS;
        nv2a_gpu_overlay(vertices, (uint32_t)weapon_wheel_build(list, count, chosen, in_hand, shown,
                                                                (float)(now - s_wheel.lifted) / LIFT_MS, vertices),
                         SHOW_MS, shown);
    } else if (s_wheel.open) {
        nv2a_gpu_overlay(NULL, 0, 0, 0);
        for (i = 0; i < count; i++)
            if (list[i].id == s_wheel.chosen_id && list[i].usable && i != in_hand) s_wheel.choice = list[i].id;
        s_wheel.closed = now;
        s_wheel.settling = 1;
    }
    s_wheel.open = held;
    /* The stick that chose is still pushed as the bumper is let go: the view
     * gets it back once it has been at rest, or after a moment. */
    if (held || now - s_wheel.closed > SETTLE_MS ||
            (float)stick_x * (float)stick_x + (float)stick_y * (float)stick_y < 8000.0f * 8000.0f) s_wheel.settling = 0;
    usb_gamepad_keep(WHEEL_BUTTON, held || s_wheel.settling, KEEP_MS);
    if (s_wheel.choice && now - s_wheel.closed > WAIT_MS) s_wheel.choice = 0;
}

void pc_wheel_look(int *dx, int *dy)
{
    *dx = *dy = 0;
    if (!s_wheel.open) xbox_FramebufferMouseDelta(dx, dy);
    *dx += s_wheel.look_x;
    *dy += s_wheel.look_y;
    s_wheel.look_x = s_wheel.look_y = 0;
}

int pc_wheel_choice(void)
{
    return (int)InterlockedExchange(&s_wheel.choice, 0);
}
