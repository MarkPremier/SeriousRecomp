/* Field of view, crosshair and key pictures (issue #6).
 *
 * The game kept the PC version's variables, and still reads them: plr_fFOV,
 * the weapons' view angles (one each) and hud_fCrosshairScale. Nothing on the
 * Xbox sets them. The disc has one crosshair; the others, and the keys in
 * place of the controller's buttons, are drawn here and take the place of the
 * game's pictures in the renderer, which knows a picture by a hash of its
 * bytes. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "pc_view.h"

extern ptrdiff_t g_xbox_mem_offset;
extern void nv2a_gpu_set_texture_override(uint64_t hash, const uint32_t *bgra, uint32_t width, uint32_t height, uint32_t levels);

#define VIEW_WORD(va)  (*(uint32_t *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(va)))
#define VIEW_FLOAT(va) (*(float *)((uintptr_t)g_xbox_mem_offset + (uint32_t)(va)))
#define PLR_FOV         0x00407B00u
#define CROSSHAIR_SCALE 0x0041E1F8u
#define WEAPON_FOVS     0x00483C70u
#define WEAPONS         17
#define CROSSHAIR_IMAGE 0x00484670u
#define NETWORK_OBJECT  0x004A2AE0u
#define GAME_FOV        90.0f
#define GAME_SCALE      3.0f
#define SNIPER          13
#define CROSSHAIR_HASH  0x079C350383332D32ull   /* XBox_cross.tex */

static float view_fov = GAME_FOV, weapon_more, crosshair_size = 1;
static int crosshair, crosshair_shown;
static float weapon_own[WEAPONS];

/* ---- pictures ---- */
#define SIDE 128
#define LEVELS 8
static float line_distance(float x, float y, float ax, float ay, float bx, float by)
{
    float dx = bx - ax, dy = by - ay, along = dx * dx + dy * dy;
    along = along > 0 ? ((x - ax) * dx + (y - ay) * dy) / along : 0;
    along = along < 0 ? 0 : along > 1 ? 1 : along;
    return hypotf(x - ax - along * dx, y - ay - along * dy);
}

static float inside(float distance) { return distance <= -0.5f ? 1 : distance >= 0.5f ? 0 : 0.5f - distance; }

static uint32_t over(uint32_t below, uint32_t rgb, float alpha)
{
    float had = (below >> 24) / 255.0f, all = alpha + had * (1 - alpha);
    uint32_t out = (uint32_t)(all * 255 + 0.5f) << 24;
    for (int i = 0; i < 24; i += 8)
        if (all > 0)
            out |= (uint32_t)(((rgb >> i & 255) * alpha + (below >> i & 255) * had * (1 - alpha)) / all + 0.5f) << i;
    return out;
}

/* Each smaller copy after the one before; colours weighed by their alpha. */
static void use_picture(uint64_t hash, const uint32_t *top)
{
    static uint32_t pixels[SIDE * SIDE * 4 / 3 + 16];
    uint32_t *from = pixels, *to = pixels + SIDE * SIDE;
    memcpy(pixels, top, SIDE * SIDE * sizeof *pixels);
    for (int side = SIDE / 2; side; side /= 2) {
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x) {
                float sum[4] = {0};
                for (int i = 0; i < 4; ++i) {
                    uint32_t p = from[(2 * y + i / 2) * 2 * side + 2 * x + i % 2];
                    float alpha = (float)(p >> 24);
                    sum[3] += alpha;
                    for (int c = 0; c < 3; ++c) sum[c] += (p >> 8 * c & 255) * alpha;
                }
                uint32_t out = (uint32_t)(sum[3] / 4 + 0.5f) << 24;
                for (int c = 0; c < 3 && sum[3] > 0; ++c) out |= (uint32_t)(sum[c] / sum[3] + 0.5f) << 8 * c;
                to[y * side + x] = out;
            }
        from = to;
        to += side * side;
    }
    nv2a_gpu_set_texture_override(hash, pixels, SIDE, SIDE, LEVELS);
}

static void draw_crosshair(int kind)
{
    static uint32_t image[SIDE * SIDE];
    for (int y = 0; y < SIDE; ++y)
        for (int x = 0; x < SIDE; ++x) {
            float px = x + 0.5f - SIDE / 2, py = y + 0.5f - SIDE / 2, r = hypotf(px, py), d = 1e9f;
            if (kind == CROSSHAIR_DOT) d = r - 5;
            if (kind == CROSSHAIR_CROSS_DOT) d = r - 3;
            if (kind == CROSSHAIR_CROSS || kind == CROSSHAIR_CROSS_DOT) {
                float ax = fabsf(px), ay = fabsf(py), near = ax < ay ? ax : ay, far = ax < ay ? ay : ax;
                d = fminf(d, line_distance(near, far, 0, 11, 0, 26) - 2);
            }
            if (kind == CROSSHAIR_CIRCLE) d = fminf(fabsf(r - 20) - 1.75f, r - 2.5f);
            /* A dark rim: a white one alone is lost against the sky. */
            image[y * SIDE + x] = over(over(0, 0x000000, 0.6f * inside(d - 2)), 0xFFFFFF, inside(d));
        }
    use_picture(CROSSHAIR_HASH, image);
}

/* Strokes in a box 2 wide and 3 high. */
static const struct { char c; int n; float line[5][4]; } strokes[] = {
        {'E', 4, {{0, 0, 0, 3}, {0, 0, 2, 0}, {0, 1.5f, 1.6f, 1.5f}, {0, 3, 2, 3}}},
        {'S', 5, {{2, 0, 0, 0}, {0, 0, 0, 1.5f}, {0, 1.5f, 2, 1.5f}, {2, 1.5f, 2, 3}, {2, 3, 0, 3}}},
        {'C', 3, {{2, 0, 0, 0}, {0, 0, 0, 3}, {0, 3, 2, 3}}},
        {'N', 3, {{0, 3, 0, 0}, {0, 0, 2, 3}, {2, 3, 2, 0}}},
        {'T', 2, {{0, 0, 2, 0}, {1, 0, 1, 3}}},
        {'R', 5, {{0, 3, 0, 0}, {0, 0, 2, 0}, {2, 0, 2, 1.5f}, {2, 1.5f, 0, 1.5f}, {0.8f, 1.5f, 2, 3}}},
        {'X', 2, {{0, 0, 2, 3}, {2, 0, 0, 3}}},
        {'Y', 3, {{0, 0, 1, 1.4f}, {2, 0, 1, 1.4f}, {1, 1.4f, 1, 3}}},
};

static void draw_key(uint64_t hash, const char *name)
{
    static uint32_t image[SIDE * SIDE];
    int count = (int)strlen(name);
    float unit = count == 1 ? 20.0f : count == 3 ? 12.0f : 7.4f, step = unit * 2.85f, thick = count == 1 ? 6.0f : count == 3 ? 4.6f : 3.6f;
    float left = SIDE / 2 - (step * (count - 1) + unit * 2) / 2, top = SIDE / 2 - 1.5f * unit;
    for (int y = 0; y < SIDE; ++y)
        for (int x = 0; x < SIDE; ++x) {
            float px = x + 0.5f, py = y + 0.5f, letter = 1e9f;
            float qx = fabsf(px - SIDE / 2) - (SIDE / 2 - 18), qy = fabsf(py - SIDE / 2) - (SIDE / 2 - 30);
            float key = hypotf(qx > 0 ? qx : 0, qy > 0 ? qy : 0) + fminf(fmaxf(qx, qy), 0) - 14;
            for (int i = 0; i < count; ++i)
                for (size_t k = 0; k < sizeof strokes / sizeof strokes[0]; ++k)
                    for (int s = 0; strokes[k].c == name[i] && s < strokes[k].n; ++s) {
                        const float *l = strokes[k].line[s], at = left + i * step;
                        letter = fminf(letter, line_distance(px, py, at + l[0] * unit, top + l[1] * unit, at + l[2] * unit, top + l[3] * unit));
                    }
            uint32_t p = over(0, 0x00A040, inside(key));       /* the rim, green as the footer's line */
            p = over(p, 0x0C2A14, inside(key + 5));
            image[y * SIDE + x] = over(p, 0xFFF000, inside(letter - thick));
        }
    use_picture(hash, image);
}

/* ---- */
void pc_view_set(float fov, float weapon, int kind, float size)
{
    view_fov = fov;
    weapon_more = weapon;
    crosshair_size = size;
    crosshair = kind;
    int shown = kind == CROSSHAIR_OFF ? CROSSHAIR_ORIGINAL : kind;
    if (shown == crosshair_shown) return;
    crosshair_shown = shown;
    if (shown) draw_crosshair(shown);
    else nv2a_gpu_set_texture_override(CROSSHAIR_HASH, NULL, 0, 0, 0);
}

void pc_view_frame(void)
{
    static int touched;
    if (!touched && view_fov == GAME_FOV && !weapon_more && crosshair_size == 1) return;
    if (!VIEW_FLOAT(WEAPON_FOVS)) return;      /* the game fills these in as it starts */
    if (!touched)
        for (int i = 0; i < WEAPONS; ++i) weapon_own[i] = VIEW_FLOAT(WEAPON_FOVS + 4 * i);
    touched = 1;
    VIEW_FLOAT(PLR_FOV) = view_fov;
    VIEW_FLOAT(CROSSHAIR_SCALE) = GAME_SCALE * crosshair_size;
    for (int i = 1; i < WEAPONS; ++i) VIEW_FLOAT(WEAPON_FOVS + 4 * i) = weapon_own[i] + weapon_more;
}

float pc_view_fov(float fov)
{
    if (fov != GAME_FOV || view_fov == GAME_FOV) return fov;
    uint32_t at = VIEW_WORD(NETWORK_OBJECT);
    at = at ? VIEW_WORD(at + 0x14) : 0;
    at = at ? VIEW_WORD(at + 0x10) : 0;
    at = at && VIEW_WORD(at) ? VIEW_WORD(at + 4) : 0;
    at = at ? VIEW_WORD(at + 0x390) : 0;       /* Sam's weapons */
    return at && VIEW_WORD(at + 0x114) == SNIPER && VIEW_FLOAT(at + 0x140) == GAME_FOV && VIEW_FLOAT(at + 0x144) == GAME_FOV
                   ? view_fov : fov;
}

int pc_view_hides(uint32_t picture) { return picture == CROSSHAIR_IMAGE && crosshair == CROSSHAIR_OFF; }

void pc_view_prompts(int keys, int footers)
{
    /* ButtonA, B, X and Y.tex in Textures\Menu. */
    static const struct { uint64_t hash; const char *name; } buttons[] = {
            {0x73BEF0621E88216Dull, "ENTER"}, {0x6A0080B1DD802F66ull, "ESC"},
            {0x96E7B49B35C45281ull, "X"}, {0xD62E64FD67F1ABA2ull, "Y"}};
    static const uint32_t texts[] = {0x00405B10u, 0x00405C40u};    /* "Press 'START' to ...", "Please press START to ..." */
    static int shown, shown_footers;
    for (int i = 0; i < 4 && footers != shown_footers; ++i)
        if (footers) draw_key(buttons[i].hash, buttons[i].name);
        else nv2a_gpu_set_texture_override(buttons[i].hash, NULL, 0, 0, 0);
    shown_footers = footers;
    for (int i = 0; i < 2 && keys != shown; ++i)
        for (uint32_t at = texts[i]; at < texts[i] + 28; ++at) {
            char *word = (char *)((uintptr_t)g_xbox_mem_offset + at);
            if (!memcmp(word, keys ? "START" : "ENTER", 5)) { memcpy(word, keys ? "ENTER" : "START", 5); break; }
        }
    shown = keys;
}
