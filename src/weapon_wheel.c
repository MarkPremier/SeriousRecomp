/* The weapon wheel's picture (weapon_wheel.h). The shape is Turok Evolution's;
 * the look is this game's: NETRICSA's green panels with their scan lines, the
 * green boxes and coloured guns of the weapon icons, and the yellow letters
 * with a red rim of the menus and the counters (Boink.fnt). */
#include "weapon_wheel.h"

#include <math.h>
#include <string.h>

#define PI 3.14159265f

/* In the picture's heights: a disc in the middle with the chosen weapon's name,
 * the weapons round it, and a thin line round them. */
#define DISC       0.168f
#define RING_IN    0.184f
#define RING_OUT   0.420f
#define LIFT       0.014f               /* the chosen one, out of the ring */
#define OUTER      0.442f
#define GAP        0.009f               /* between two weapons */
#define LINE       0.0022f              /* a thin line */
#define FEATHER    0.0012f              /* an edge's soft rim: about a pixel at 1080 lines */
#define NAME_SIZE  0.030f               /* a line of a weapon's name */
#define AMMO_SIZE  0.026f
#define TITLE_SIZE 0.046f               /* the chosen one's, in the middle */
#define COUNT_SIZE 0.040f

typedef struct Colour { float r, g, b, a; } Colour;

/* A piece's colours at its inside and its outside. */
static const Colour k_slice[2]  = {{0.00f, 0.13f, 0.02f, 0.80f}, {0.01f, 0.27f, 0.04f, 0.84f}};
static const Colour k_empty[2]  = {{0.00f, 0.07f, 0.01f, 0.62f}, {0.00f, 0.12f, 0.02f, 0.66f}};
static const Colour k_chosen[2] = {{0.03f, 0.36f, 0.03f, 0.90f}, {0.16f, 0.74f, 0.06f, 0.94f}};
static const Colour k_middle    = {0.00f, 0.13f, 0.02f, 0.90f};
static const Colour k_line      = {0.10f, 0.62f, 0.12f, 0.90f};
static const Colour k_line_off  = {0.07f, 0.42f, 0.09f, 0.80f};
static const Colour k_accent    = {0.42f, 1.00f, 0.22f, 1.00f};
static const Colour k_hand      = {1.00f, 0.86f, 0.00f, 1.00f};
static const Colour k_no        = {0.90f, 0.12f, 0.05f, 1.00f};      /* pointed to, but empty */
/* The letters have their own yellow and red; these are over them. The menus'
 * for what is not selected, and darker for what cannot be. */
static const Colour k_text      = {1.00f, 1.00f, 1.00f, 1.00f};
static const Colour k_text_dim  = {0.88f, 0.72f, 1.00f, 1.00f};
static const Colour k_text_off  = {0.85f, 0.42f, 1.00f, 0.85f};

/* By the game's number for the weapon. The names it gives them as they are
 * picked up; the long ones in its statistics ("M1-A2 Tommygun") have no room. */
static const char *const k_names[WHEEL_MAX + 1] = {
    "", "Knife", "Colt", "Double Colt", "Shotgun", "Double Shotgun", "Tommygun", "Minigun", "Rocket Launcher",
    "Grenade Launcher", "Chainsaw", "Flamethrower", "Lasergun", "Sniper", "Cannon", "Serious Bomb",
};

/* ── The font ─────────────────────────────────────────────────── */

/* Boink.fnt: "FONN", 2, 8 empty bytes, the texture's path ("DFNM", its
 * length and itself), a cell's width and height, and for each of 256
 * characters its cell's corner in the texture and the columns of it that the
 * character starts and ends at. Its small letters are its capitals again: the
 * game draws them smaller, on the same line. */
#define FNT_GLYPHS  256
#define FNT_APART   (-7.0f)             /* pixels between two characters: their rims overlap */
#define FNT_CAPITAL 0.56f               /* of a cell, how high a capital is */
#define FNT_FOOT    0.84f               /* and where the line is it stands on */
#define SMALL       0.78f

typedef struct Glyph { float width, left, top, right, bottom; } Glyph;
static Glyph s_glyphs[FNT_GLYPHS];
static float s_line;                    /* a character's height in pixels */
static int s_font;
static uint32_t s_pictures;             /* by number: shown by its picture */
/* The part of its place that is drawn on, and its outline: the furthest pixels
 * in OUTLINE directions, from that part's middle (right, down). */
#define OUTLINE 16
static struct { int left, top, right, bottom; float outline[OUTLINE][2]; } s_drawn[WHEEL_MAX + 1];

static uint32_t little32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int weapon_wheel_font(uint32_t *atlas, const uint8_t *fnt, size_t size)
{
    size_t at = 24;
    uint32_t high;
    int c, x, y;
    s_font = 0;
    if (size < at || memcmp(fnt, "FONN", 4) || memcmp(fnt + 16, "DFNM", 4) || little32(fnt + 20) > 256) return 0;
    at += little32(fnt + 20);
    if (size < at + 8 + FNT_GLYPHS * 16) return 0;
    high = little32(fnt + at + 4);
    if (high < 8 || high > 128) return 0;
    for (c = 0; c < FNT_GLYPHS; c++) {
        const uint8_t *g = fnt + at + 8 + c * 16;
        const uint32_t left = little32(g), top = little32(g + 4), start = little32(g + 8), end = little32(g + 12);
        if (left > WHEEL_FONT_WIDTH || top > WHEEL_FONT_HEIGHT - high || start > end || end > 128 ||
                left + end > WHEEL_FONT_WIDTH) {
            if (c >= 32 && c < 127) return 0;                   /* one of those used here */
            continue;
        }
        s_glyphs[c].width = (float)(end - start) + FNT_APART;
        s_glyphs[c].left = (float)(left + start) / WHEEL_ATLAS_WIDTH;
        s_glyphs[c].right = (float)(left + end) / WHEEL_ATLAS_WIDTH;
        s_glyphs[c].top = (float)top / WHEEL_ATLAS_HEIGHT;
        s_glyphs[c].bottom = (float)(top + high) / WHEEL_ATLAS_HEIGHT;
    }
    s_line = (float)high;
    /* The texture's last corner is clear of characters. */
    /* NETRICSA's scan lines, beside it: four pixels each, light and dark. */
    for (y = 0; y < WHEEL_LINES; y++) {
        static const uint32_t light[4] = {0xFFFFFFFFu, 0xFFE6E6E6u, 0xFF9A9A9Au, 0xFFE6E6E6u};
        for (x = 0; x < WHEEL_LINES; x++) atlas[y * WHEEL_ATLAS_WIDTH + WHEEL_LINES_LEFT + x] = light[y & 3];
    }
    for (y = WHEEL_FONT_HEIGHT - 8; y < WHEEL_FONT_HEIGHT; y++)
        for (x = WHEEL_FONT_WIDTH - 8; x < WHEEL_FONT_WIDTH; x++) atlas[y * WHEEL_ATLAS_WIDTH + x] = 0xFFFFFFFFu;
    s_font = 1;
    return 1;
}

void weapon_wheel_use_pictures(const uint32_t *atlas, uint32_t ids)
{
    int id, x, y, k, left, top;
    s_pictures = 0;
    for (id = 1; id <= WHEEL_MAX; id++) {
        int l = WHEEL_PICTURE_WIDTH, t = WHEEL_PICTURE_HEIGHT, r = 0, b = 0;
        float furthest[OUTLINE];
        for (k = 0; k < OUTLINE; k++) furthest[k] = -1e9f;
        if (!(ids >> id & 1)) continue;
        weapon_wheel_picture_place(id, 0, &left, &top);
        for (y = 0; y < WHEEL_PICTURE_HEIGHT; y++)
            for (x = 0; x < WHEEL_PICTURE_WIDTH; x++)
                if (atlas[(top + y) * WHEEL_ATLAS_WIDTH + left + x] >> 24) {
                    if (x < l) l = x;
                    if (x >= r) r = x + 1;
                    if (y < t) t = y;
                    if (y >= b) b = y + 1;
                    for (k = 0; k < OUTLINE; k++) {
                        float a = 2 * PI * (float)k / OUTLINE, far = cosf(a) * (float)x + sinf(a) * (float)y;
                        if (far <= furthest[k]) continue;
                        furthest[k] = far;
                        s_drawn[id].outline[k][0] = (float)x;
                        s_drawn[id].outline[k][1] = (float)y;
                    }
                }
        if (r <= l || b <= t) continue;
        for (k = 0; k < OUTLINE; k++) {
            s_drawn[id].outline[k][0] -= (float)(l + r) / 2;
            s_drawn[id].outline[k][1] -= (float)(t + b) / 2;
        }
        s_drawn[id].left = l; s_drawn[id].top = t; s_drawn[id].right = r; s_drawn[id].bottom = b;
        s_pictures |= 1u << id;
    }
}

void weapon_wheel_picture_place(int id, int pale, int *left, int *top)
{
    int place = id - 1 + (pale ? WHEEL_MAX : 0);
    *left = place % 4 * WHEEL_PICTURE_WIDTH;
    *top = WHEEL_FONT_HEIGHT + place / 4 * WHEEL_PICTURE_HEIGHT;
}

/* ── Triangles ────────────────────────────────────────────────── */

typedef struct Drawing {
    float *out;
    int count;
    float shown, scale;
} Drawing;

static Colour between(Colour a, Colour b, float t)
{
    const Colour c = {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
    return c;
}

/* On NETRICSA's scan lines instead of a plain colour: where in the lines'
 * image a place of the wheel is. */
static float lines_u(float x) { return (WHEEL_LINES_LEFT + (x + 0.5f) * WHEEL_LINES) / WHEEL_ATLAS_WIDTH; }
static float lines_v(float y) { return (y + 0.5f) * WHEEL_LINES / WHEEL_ATLAS_HEIGHT; }

static void vertex(Drawing *d, float x, float y, float u, float v, Colour c, float alpha)
{
    float *o = d->out + d->count++ * WHEEL_FLOATS;
    o[0] = x * d->scale; o[1] = y * d->scale; o[2] = u; o[3] = v;
    o[4] = c.r; o[5] = c.g; o[6] = c.b; o[7] = c.a * alpha * d->shown;
}

/* Four corners (x, y, alpha), in order round the quad, the first two of one
 * plain colour and the others of another. */
static void quad(Drawing *d, const float p[4][3], int lined, Colour near, Colour far)
{
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    const float u = (WHEEL_FONT_WIDTH - 4.0f) / WHEEL_ATLAS_WIDTH, v = (WHEEL_FONT_HEIGHT - 4.0f) / WHEEL_ATLAS_HEIGHT;
    int i;
    if (d->count + 6 > WHEEL_VERTICES) return;
    for (i = 0; i < 6; i++) {
        const float *q = p[order[i]];
        vertex(d, q[0], q[1], lined ? lines_u(q[0]) : u, lined ? lines_v(q[1]) : v, order[i] < 2 ? near : far, q[2]);
    }
}

/* A piece of a ring from angle `from` to `to` (clockwise from the top),
 * `inset` in from both ends, its edges softened; of one colour inside and
 * another outside. A whole ring has no ends. */
static void band(Drawing *d, float in, float out, float from, float to, float inset, int lined, Colour inside, Colour outside)
{
    const float radius[4] = {in - FEATHER, in, out, out + FEATHER}, ring_alpha[4] = {0, 1, 1, 0};
    const int whole = to - from > 2 * PI - 1e-4f && inset == 0;
    int steps = (int)((to - from) / 0.05f) + 1, r, s;
    for (r = 0; r < 3; r++)
        for (s = whole ? 0 : -1; s < steps + !whole; s++) {
            float p[4][3];
            int k;
            for (k = 0; k < 4; k++) {
                int ring = r + (k >= 2), side = s + (k == 1 || k == 2);
                float R = radius[ring], a, end = 1.0f;
                float first = from + inset / (R > inset ? R : inset), last = to - inset / (R > inset ? R : inset);
                if (last < first) first = last = (from + to) / 2;
                if (side < 0) a = first - FEATHER / R, end = 0.0f;
                else if (side > steps) a = last + FEATHER / R, end = 0.0f;
                else a = first + (last - first) * side / steps;
                p[k][0] = sinf(a) * R; p[k][1] = -cosf(a) * R; p[k][2] = ring_alpha[ring] * end;
            }
            quad(d, (const float (*)[3])p, lined, r < 2 ? inside : outside, r < 1 ? inside : outside);
        }
}

/* A piece's side at angle `at`, `inset` in from it on the side of `way` (1:
 * clockwise), as `wide` as a line. */
static void side_line(Drawing *d, float in, float out, float at, float inset, int way, float wide, Colour c)
{
    const float along[2] = {sinf(at), -cosf(at)}, across[2] = {cosf(at) * (float)way, sinf(at) * (float)way};
    const float off[4] = {inset - FEATHER, inset, inset + wide, inset + wide + FEATHER}, alpha[4] = {0, 1, 1, 0};
    int i, k;
    for (i = 0; i < 3; i++) {
        float p[4][3];
        for (k = 0; k < 4; k++) {
            const int o = i + (k >= 2);
            const float far = k == 1 || k == 2 ? out : in, r = sqrtf(far * far - off[o] * off[o]);
            p[k][0] = along[0] * r + across[0] * off[o];
            p[k][1] = along[1] * r + across[1] * off[o];
            p[k][2] = alpha[o];
        }
        quad(d, (const float (*)[3])p, 0, c, c);
    }
}

/* A round plate, its edge softened. */
static void disc(Drawing *d, float radius, Colour c)
{
    int s, k;
    for (s = 0; s < 96; s++) {
        float a = 2 * PI * (float)s / 96, b = 2 * PI * (float)(s + 1) / 96;
        for (k = 0; k < 2; k++) {
            const float in = k ? radius : 0, out = k ? radius + FEATHER : radius;
            const float p[4][3] = {{sinf(a) * in, -cosf(a) * in, 1}, {sinf(b) * in, -cosf(b) * in, 1},
                                   {sinf(b) * out, -cosf(b) * out, k ? 0.0f : 1.0f}, {sinf(a) * out, -cosf(a) * out, k ? 0.0f : 1.0f}};
            quad(d, p, 1, c, c);
        }
    }
}

/* A level line centred on (0, y), gone at its ends. */
static void rule(Drawing *d, float y, float half, Colour c)
{
    int side;
    for (side = -1; side <= 1; side += 2) {
        const float x = half * (float)side;
        const float p[4][3] = {{0, y - LINE / 2, 1}, {0, y + LINE / 2, 1}, {x, y + LINE / 2, 0}, {x, y - LINE / 2, 0}};
        quad(d, p, 0, c, c);
    }
}

/* A character of the font, and how large for one of `size`: a capital's height. */
static const Glyph *letter(char c, float size, float *scale)
{
    const int small = c >= 'a' && c <= 'z';
    *scale = size / (FNT_CAPITAL * s_line) * (small ? SMALL : 1.0f);
    return &s_glyphs[(uint8_t)(small ? c - 'a' + 'A' : c)];
}

static float text_width(const char *text, size_t length, float size)
{
    float width = 0, scale;
    size_t i;
    for (i = 0; i < length; i++) {
        const Glyph *g = letter(text[i], size, &scale);
        width += g->width * scale;
    }
    return width;
}

/* `text` centred on (x, y), its capitals `size` high. */
static void draw_text(Drawing *d, const char *text, size_t length, float x, float y, float size, Colour c)
{
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    size_t i;
    x -= text_width(text, length, size) / 2;
    y += size / 2;                      /* the line they stand on */
    for (i = 0; i < length; i++) {
        float scale;
        const Glyph *g = letter(text[i], size, &scale);
        const float wide = (g->right - g->left) * WHEEL_ATLAS_WIDTH * scale;
        const float top = y - FNT_FOOT * s_line * scale, bottom = top + s_line * scale;
        const float p[4][4] = {{x, top, g->left, g->top}, {x + wide, top, g->right, g->top},
                               {x + wide, bottom, g->right, g->bottom}, {x, bottom, g->left, g->bottom}};
        int k;
        if (d->count + 6 > WHEEL_VERTICES) return;
        for (k = 0; text[i] != ' ' && k < 6; k++)
            vertex(d, p[order[k]][0], p[order[k]][1], p[order[k]][2], p[order[k]][3], c, 1.0f);
        x += g->width * scale;
    }
}

/* A weapon's picture centred on (x, y). */
static void draw_picture(Drawing *d, const WheelWeapon *weapon, int on, float x, float y, float wide, float high)
{
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    const float light = on ? 1.0f : 0.86f;
    const Colour c = weapon->usable ? (Colour){light, light, light, 1.0f} : (Colour){0.45f, 0.80f, 0.45f, 0.38f};
    const float edge = 0.5f;            /* not the pixels past it */
    int left, top, i, id = weapon->id;
    float p[4][4];
    if (d->count + 6 > WHEEL_VERTICES) return;
    weapon_wheel_picture_place(weapon->id, !weapon->usable, &left, &top);
    for (i = 0; i < 4; i++) {
        int right = i == 1 || i == 2, bottom = i >= 2;
        p[i][0] = x + (right ? wide : -wide) / 2;
        p[i][1] = y + (bottom ? high : -high) / 2;
        p[i][2] = (left + (right ? s_drawn[id].right - edge : s_drawn[id].left + edge)) / WHEEL_ATLAS_WIDTH;
        p[i][3] = (top + (bottom ? s_drawn[id].bottom - edge : s_drawn[id].top + edge)) / WHEEL_ATLAS_HEIGHT;
    }
    for (i = 0; i < 6; i++) vertex(d, p[order[i]][0], p[order[i]][1], p[order[i]][2], p[order[i]][3], c, 1.0f);
}

#define LEADING 0.22f                   /* between two lines of a name */
/* A weapon's name on one line, or two at the space that evens them, with its
 * ammunition under it, all centred on (x, y) and shrunk to `room` across.
 * `ruled` puts a line above the name and one between it and the ammunition. */
static void draw_weapon(Drawing *d, const WheelWeapon *weapon, float x, float y, float room, float name_size,
                        float ammo_size, int ruled, Colour name_colour, Colour ammo_colour)
{
    const char *name = weapon->id > 0 && weapon->id <= WHEEL_MAX ? k_names[weapon->id] : "", *space, *cut = NULL;
    size_t length = strlen(name), ammo = strlen(weapon->ammo);
    const float apart = ruled ? 0.030f : 0.008f;    /* the name and what is above and under it */
    float widest = text_width(name, length, name_size), height, scale = 1.0f, shrink;
    for (space = strchr(name, ' '); space; space = strchr(space + 1, ' ')) {
        float a = text_width(name, (size_t)(space - name), name_size);
        float b = text_width(space + 1, strlen(space + 1), name_size);
        if (a < b) a = b;
        if (a < widest) widest = a, cut = space;
    }
    if (widest > room) scale = room / widest;
    shrink = text_width(weapon->ammo, ammo, ammo_size);
    if (shrink > room) ammo_size *= room / shrink;
    name_size *= scale;
    height = name_size * (cut ? 2 + LEADING : 1) + (ammo ? ammo_size + apart : 0);
    y += name_size / 2 - height / 2;
    if (ruled) rule(d, y - name_size / 2 - apart / 2, room / 2, k_line);
    if (cut) {
        draw_text(d, name, (size_t)(cut - name), x, y, name_size, name_colour);
        y += name_size * (1 + LEADING);
        name = cut + 1;
        length = strlen(name);
    }
    draw_text(d, name, length, x, y, name_size, name_colour);
    y += name_size / 2;
    if (ruled) rule(d, y + apart / 2, room / 2, k_line);
    if (ammo) draw_text(d, weapon->ammo, ammo, x, y + apart + ammo_size / 2, ammo_size, ammo_colour);
}

/* ── The wheel ────────────────────────────────────────────────── */

/* Whether a point is well on the piece of the ring at angle `at` (`half` to
 * each side). */
static int point_on_piece(float x, float y, float at, float half, int count)
{
    const float margin = 0.012f;
    float radius = sqrtf(x * x + y * y), off = atan2f(x, -y) - at;
    off -= 2 * PI * floorf(off / (2 * PI) + 0.5f);
    return radius > RING_IN + margin && radius < RING_OUT - margin &&
           (count < 2 || (half - fabsf(off)) * radius > GAP / 2 + 0.007f);
}

/* The same for a box round (x, y), `wide` and `high` to each side. */
static int on_piece(float x, float y, float wide, float high, float at, float half, int count)
{
    int k;
    for (k = 0; k < 4; k++)
        if (!point_on_piece(x + (k & 1 ? wide : -wide), y + (k & 2 ? high : -high), at, half, count)) return 0;
    return 1;
}

/* And for a weapon's picture, `scale` a pixel: its outline, not its corners. */
static int picture_on_piece(int id, float x, float y, float scale, float at, float half, int count)
{
    int k;
    for (k = 0; k < OUTLINE; k++)
        if (!point_on_piece(x + s_drawn[id].outline[k][0] * scale, y + s_drawn[id].outline[k][1] * scale, at, half,
                            count)) return 0;
    return 1;
}

/* How wide text about three lines high can be in the middle of a piece. */
static float text_room(float at, float half, int count)
{
    const float middle = (RING_IN + RING_OUT) / 2;
    float wide = 0.115f;
    while (wide > 0.04f && !on_piece(sinf(at) * middle, -cosf(at) * middle, wide, 0.044f, at, half, count)) wide -= 0.0025f;
    return 2 * wide;
}

/* A weapon's picture with its ammunition under it, as large as the piece has
 * room for; moved out with the piece by `lift`. */
static void draw_pictured(Drawing *d, const WheelWeapon *weapon, int on, float at, float half, int count, float lift,
                          Colour c)
{
    const float across = (float)(s_drawn[weapon->id].right - s_drawn[weapon->id].left);
    const float down = (float)(s_drawn[weapon->id].bottom - s_drawn[weapon->id].top);
    /* Sizes are of the longer side: a narrow picture is not a tall one. */
    const float w = across > down ? 1.0f : across / down, h = across > down ? down / across : 1.0f;
    size_t ammo = strlen(weapon->ammo);
    float line = ammo ? AMMO_SIZE : 0, text = text_width(weapon->ammo, ammo, AMMO_SIZE) / 2, size = AMMO_SIZE;
    const float middle = (RING_IN + RING_OUT) / 2, small = 0.06f;
    float best = small, best_at = middle, side, words = text < 0.055f ? text : 0.055f, x, y;
    int step;
    /* In the middle, or as far from it as makes the picture larger. */
    for (step = 0; step < 17; step++) {
        float radius = middle + 0.005f * (float)(step & 1 ? (step + 1) / 2 : -step / 2);
        x = sinf(at) * radius; y = -cosf(at) * radius;
        for (side = 0.19f; side > best * 1.03f; side -= 0.004f)
            if (picture_on_piece(weapon->id, x, y - line / 2, side * w / across, at, half, count) &&
                    (!ammo || on_piece(x, y + side * h / 2, words, line / 2, at, half, count))) {
                best = side; best_at = radius;
                break;
            }
    }
    x = sinf(at) * (best_at + lift); y = -cosf(at) * (best_at + lift);
    draw_picture(d, weapon, on, x, y - line / 2, best * w, best * h);
    if (!ammo) return;
    if (text > words) size *= words / text;
    draw_text(d, weapon->ammo, ammo, x, y + best * h / 2, size, c);
}

int weapon_wheel_pick(int count, int previous, float x, float y)
{
    float angle, place;
    int chosen;
    if (count <= 0) return -1;
    if (previous >= count) previous = -1;
    if (x * x + y * y < 0.5f * 0.5f) return previous;
    angle = atan2f(x, y);                                  /* clockwise from the top */
    place = angle / (2 * PI) * (float)count;
    if (previous >= 0) {
        float away = place - (float)previous;
        away -= (float)count * floorf(away / (float)count + 0.5f);
        if (fabsf(away) < 0.58f) return previous;          /* over the edge by a little */
    }
    chosen = (int)floorf(place + 0.5f) % count;
    return chosen < 0 ? chosen + count : chosen;
}

int weapon_wheel_build(const WheelWeapon *weapons, int count, int chosen, int in_hand, float shown, float lifted,
                       float *out)
{
    const float away = shown < 0 ? 1 : shown > 1 ? 0 : 1 - shown;
    Drawing d = {out, 0, 1 - away, 1 - 0.07f * away * away};      /* it comes up as it fades in */
    const float middle = (RING_IN + RING_OUT) / 2;
    float step, half;
    int i, k, named = chosen >= 0 && chosen < count ? chosen : in_hand;
    if (!s_font || count <= 0 || count > WHEEL_MAX) return 0;
    lifted = lifted < 0 ? 0 : lifted > 1 ? 1 : lifted;
    lifted = lifted * (2 - lifted);
    step = 2 * PI / (float)count;
    half = step / 2;
    disc(&d, DISC, k_middle);
    band(&d, DISC - LINE, DISC, 0, 2 * PI, 0, 0, k_line, k_line);
    band(&d, DISC - 0.013f, DISC - 0.011f, 0, 2 * PI, 0, 0, k_line_off, k_line_off);
    band(&d, OUTER - LINE / 2, OUTER, 0, 2 * PI, 0, 0, k_line_off, k_line_off);
    for (k = 0; k < 4; k++)                 /* brackets, as the crosshair and NETRICSA's circles have */
        band(&d, OUTER, OUTER + 0.009f, PI / 4 + PI / 2 * (float)k - 0.24f, PI / 4 + PI / 2 * (float)k + 0.24f, 0, 1,
             k_line, k_line);
    for (i = 0; i < count; i++) {
        const WheelWeapon *weapon = &weapons[i];
        const int on = i == chosen;
        const float at = step * (float)i, from = at - half, to = at + half, lift = on ? LIFT * lifted : 0;
        const Colour *plain = weapon->usable ? k_slice : k_empty;
        const Colour text = !weapon->usable ? k_text_off : on ? k_text : k_text_dim;
        const Colour rim = !weapon->usable ? (on ? k_no : k_line_off) : on ? k_accent : k_line;
        const float in = RING_IN + lift, out_ = RING_OUT + lift, wide = on ? 2 * LINE : LINE;
        Colour c[2];
        for (k = 0; k < 2; k++) c[k] = on && weapon->usable ? between(plain[k], k_chosen[k], 0.4f + 0.6f * lifted) : plain[k];
        band(&d, in, out_, from, to, GAP / 2, 1, c[0], c[1]);
        band(&d, in, in + wide, from, to, GAP / 2, 0, rim, rim);
        band(&d, out_ - wide, out_, from, to, GAP / 2, 0, rim, rim);
        if (count > 1) {
            side_line(&d, in, out_, from, GAP / 2, 1, wide, rim);
            side_line(&d, in, out_, to, GAP / 2, -1, wide, rim);
        }
        if (on) band(&d, DISC - 0.006f, DISC + 0.002f, from, to, GAP / 2, 0, rim, rim);    /* what the stick points to */
        if (i == in_hand) band(&d, in, in + 0.007f, from, to, GAP / 2, 0, k_hand, k_hand);
        if (weapon->id > 0 && weapon->id <= WHEEL_MAX && s_pictures >> weapon->id & 1)
            draw_pictured(&d, weapon, on, at, half, count, lift, text);
        else draw_weapon(&d, weapon, sinf(at) * (middle + lift), -cosf(at) * (middle + lift), text_room(at, half, count),
                         NAME_SIZE, AMMO_SIZE, 0, text, text);
    }
    if (named >= 0 && named < count)
        draw_weapon(&d, &weapons[named], 0, 0, 0.27f, TITLE_SIZE, COUNT_SIZE, 1, k_text,
                    weapons[named].usable ? k_text : k_text_off);
    return d.count;
}
