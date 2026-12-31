/* The weapon wheel's pictures (weapon_wheel.h), as Turok Evolution's: each
 * weapon's own model from the player's game files, drawn once at start-up.
 * Nothing of the game's art is in this program. Every offset is checked: a
 * file that is not as expected leaves its weapon with its name. */
#include "weapon_wheel.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kernel/texture_image.h"

#define FINE 3                          /* drawn this much larger, then averaged */
#define WIDE (WHEEL_PICTURE_WIDTH * FINE)
#define HIGH (WHEEL_PICTURE_HEIGHT * FINE)
#define MAX_TRIANGLES 4096
#define MAX_VERTICES  4096
#define MAX_IMAGES    8
#define MAX_PATH_SIZE 128

/* The models lying in the levels to be picked up, and how each is turned to
 * be seen from its side: degrees about the height, then towards the viewer,
 * then in the picture. */
static const struct { const char *name; float yaw, pitch, roll; } k_models[WHEEL_MAX + 1] = {
    {NULL, 0, 0, 0},
    {"Knife", 90, 0, 60}, {"Colt", 90, 0, 0}, {"Colt", 90, 0, 0}, {"SingleShotgun", 90, 0, 20},
    {"DoubleShotgun", 90, 0, 20}, {"TommyGun", 90, 0, 20}, {"MiniGun", 90, 0, 20}, {"RocketLauncher", 90, 0, 20},
    {"GrenadeLauncher", 90, 0, 20}, {"ChainSaw", 90, 0, 20}, {"Flamer", 90, 0, 20}, {"Laser", 90, 0, 20},
    {"Sniper", 90, 0, 20}, {"Cannon", 90, 0, 20}, {"SeriousBomb", 25, 15, 0},
};
#define DOUBLE_COLT 3
static const float k_second_colt[3] = {0.08f, -0.13f, 0.17f};       /* from the first */

/* ── The files ────────────────────────────────────────────────── */

typedef struct Image { int width, height; uint32_t *pixels; char name[32]; } Image;     /* no pixels: a shine, kept otherwise */
typedef struct Point { float p[3], n[3], u, v; } Point;
typedef struct Triangle { uint16_t corner[3]; uint16_t image; } Triangle;
typedef struct Model {
    Point points[MAX_VERTICES];
    Triangle triangles[MAX_TRIANGLES];
    Image images[MAX_IMAGES];
    int point_count, triangle_count, image_count;
} Model;

/* What is read next of a file; `bad` once it was not there. */
typedef struct Reader { const uint8_t *at, *end; int bad; } Reader;

static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t u16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static float f32(const uint8_t *p) { uint32_t bits = u32(p); float f; memcpy(&f, &bits, 4); return f; }

static const uint8_t *skip(Reader *r, size_t count, size_t each)
{
    const uint8_t *at = r->at;
    if (r->bad || count > (size_t)(r->end - at) / each) { r->bad = 1; return NULL; }
    r->at += count * each;
    return at;
}

static uint32_t number(Reader *r)
{
    const uint8_t *p = skip(r, 4, 1);
    return p ? u32(p) : 0;
}

/* A length and that many characters; `out` may be NULL. */
static void string(Reader *r, char *out, size_t size)
{
    const uint32_t length = number(r);
    const uint8_t *p = skip(r, length, 1);
    if (!out) return;
    *out = 0;
    if (!p) return;
    if (length >= size) { r->bad = 1; return; }
    memcpy(out, p, length);
    out[length] = 0;
}

/* A .tex' largest picture there is: DXT5, or DXT1 with half its bytes. */
static uint32_t *load_picture(WheelRead read, void *context, const char *path, int *width, int *height)
{
    uint8_t *file = NULL;
    uint32_t *pixels = NULL;
    size_t size;
    if (read(context, path, &file, &size) && size > 0x30 && !memcmp(file, "TVER", 4) && !memcmp(file + 0x24, "FRMC", 4)) {
        const uint32_t first = u32(file + 0x1C), bytes = u32(file + 0x2C);
        const uint32_t w = first < 16 ? u32(file + 0x10) >> first : 0, h = first < 16 ? u32(file + 0x14) >> first : 0;
        if (w >= 4 && h >= 4 && w <= 1024 && h <= 1024 && !(w & 3) && !(h & 3) && bytes <= size - 0x30 &&
                (bytes == w * h || bytes == w * h / 2) && (pixels = (uint32_t *)malloc((size_t)w * h * 4)) != NULL &&
                !texture_image_unblock(bytes == w * h ? TEXTURE_IMAGE_BC3 : TEXTURE_IMAGE_BC1, file + 0x30, bytes, w, h, pixels)) {
            free(pixels);
            pixels = NULL;
        }
        *width = (int)w;
        *height = (int)h;
    }
    free(file);
    return pixels;
}

/* A mesh file (.bm): its first, finest shape. Then its surfaces, each with the
 * first of its shader's textures and that one's places. What only glows (a
 * flash, a beam) and what has no texture here (another's effect) is left out. */
static int load_mesh(WheelRead read, void *context, const char *path, Model *m)
{
    uint8_t *file = NULL;
    size_t size;
    Reader r;
    uint32_t vertices, uvmaps, surfaces, i, k, first = (uint32_t)m->point_count;
    const uint8_t *place, *normal, *uv[8] = {0};
    int ok = 0;
    if (!read(context, path, &file, &size) || size < 16 || memcmp(file, "MESH", 4) || u32(file + 4) != 16) goto done;
    r.at = file + 16; r.end = file + size; r.bad = 0;
    vertices = number(&r); uvmaps = number(&r); surfaces = number(&r);
    skip(&r, 3, 4);
    string(&r, NULL, 0);
    skip(&r, 2, 4);
    if (r.bad || !vertices || vertices > MAX_VERTICES - first || !uvmaps || uvmaps > 8 || surfaces > 32) goto done;
    place = skip(&r, vertices, 12);
    normal = skip(&r, vertices, 12);
    for (i = 0; i < uvmaps; i++) {
        string(&r, NULL, 0);
        uv[i] = skip(&r, vertices, 8);
    }
    if (r.bad) goto done;
    for (i = 0; i < vertices; i++) {
        Point *p = &m->points[first + i];
        for (k = 0; k < 3; k++) {
            p->p[k] = f32(place + i * 12 + k * 4);
            p->n[k] = f32(normal + i * 12 + k * 4);
            if (!(fabsf(p->p[k]) < 1e5f && fabsf(p->n[k]) < 10)) goto done;
        }
        p->u = p->v = 0;
    }
    m->point_count += (int)vertices;
    for (i = 0; i < surfaces; i++) {
        uint32_t from, count, triangles, textures, uvs, colours, floats, map = 0;
        const uint8_t *corners;
        char shader[MAX_PATH_SIZE], name[32] = "";
        int image = -1;
        string(&r, NULL, 0);
        number(&r);
        from = number(&r); count = number(&r); triangles = number(&r);
        corners = skip(&r, triangles, 6);
        skip(&r, number(&r), 1);
        if (!number(&r)) continue;
        textures = number(&r); uvs = number(&r); colours = number(&r); floats = number(&r);
        string(&r, shader, sizeof shader);
        for (k = 0; k < textures && !r.bad; k++) string(&r, k ? NULL : name, sizeof name);
        for (k = 0; k < uvs && !r.bad; k++) { const uint32_t n = number(&r); if (!k) map = n; }
        skip(&r, colours, 4); skip(&r, floats, 4);
        number(&r);
        if (r.bad || from > vertices || count > vertices - from || map >= uvmaps) goto done;
        for (k = 0; k < (uint32_t)m->image_count; k++) if (!strcmp(m->images[k].name, name)) image = (int)k;
        if (image < 0 || strstr(shader, "Add.sha")) continue;
        if (!m->images[image].pixels) goto done;
        if (triangles > MAX_TRIANGLES - (uint32_t)m->triangle_count) goto done;
        for (k = from; k < from + count; k++) {
            Point *p = &m->points[first + k];
            p->u = f32(uv[map] + k * 8);
            p->v = f32(uv[map] + k * 8 + 4);
            if (!(fabsf(p->u) < 1e3f && fabsf(p->v) < 1e3f)) goto done;
        }
        for (k = 0; k < triangles; k++) {
            Triangle *t = &m->triangles[m->triangle_count++];
            int c;
            for (c = 0; c < 3; c++) {
                const uint32_t corner = u16(corners + k * 6 + c * 2);
                if (corner >= count) goto done;
                t->corner[c] = (uint16_t)(first + from + corner);
            }
            t->image = (uint16_t)image;
        }
    }
    ok = !r.bad;
done:
    free(file);
    return ok;
}

/* The path in "DFNM", its length and itself, and what is after it. */
static int file_name(const uint8_t *at, const uint8_t *end, char path[MAX_PATH_SIZE], Reader *after)
{
    if (end - at < 8 || memcmp(at, "DFNM", 4)) return 0;
    after->at = at + 4; after->end = end; after->bad = 0;
    string(after, path, MAX_PATH_SIZE);
    return !after->bad;
}

/* A model as it lies in a level (.bmc): its textures by the names the meshes
 * have for them, and its meshes. */
static int load_model(WheelRead read, void *context, const char *name, Model *m)
{
    char path[MAX_PATH_SIZE];
    uint8_t *file = NULL;
    size_t size, at;
    Reader after;
    int ok = 0, meshes;
    memset(m, 0, sizeof *m);
    snprintf(path, sizeof path, "Models\\Weapons\\%s\\%s_Item.bmc", name, name);
    if (!read(context, path, &file, &size)) goto done;
    for (meshes = 0; meshes < 2; meshes++)
        for (at = 0; at + 8 < size; at++) {
            if (memcmp(file + at, meshes ? "MESH" : "TITX", 4) || !file_name(file + at + 4, file + size, path, &after)) continue;
            if (meshes) { if (!load_mesh(read, context, path, m)) goto done; }
            else if (m->image_count < MAX_IMAGES) {
                Image *image = &m->images[m->image_count];
                string(&after, image->name, sizeof image->name);
                if (after.bad) goto done;
                image->pixels = load_picture(read, context, path, &image->width, &image->height);
                m->image_count++;
            }
        }
    ok = m->triangle_count > 0;
done:
    free(file);
    return ok;
}

/* The same once more, a little away: a pair. */
static int make_pair(Model *m, const float away[3])
{
    const int points = m->point_count, triangles = m->triangle_count;
    int i, k;
    if (points * 2 > MAX_VERTICES || triangles * 2 > MAX_TRIANGLES) return 0;
    for (i = 0; i < points; i++) {
        Point *p = &m->points[points + i];
        *p = m->points[i];
        for (k = 0; k < 3; k++) p->p[k] += away[k];
    }
    for (i = 0; i < triangles; i++) {
        Triangle *t = &m->triangles[triangles + i];
        *t = m->triangles[i];
        for (k = 0; k < 3; k++) t->corner[k] = (uint16_t)(t->corner[k] + points);
    }
    m->point_count *= 2;
    m->triangle_count *= 2;
    return 1;
}

/* ── The drawing ──────────────────────────────────────────────── */

typedef struct Dot { float depth, rgb[3]; } Dot;           /* depth 0: nothing here */

static void sample(const Image *image, float u, float v, float *rgb)
{
    float x = (u - floorf(u)) * image->width - 0.5f, y = (v - floorf(v)) * image->height - 0.5f;
    int x0 = (int)floorf(x), y0 = (int)floorf(y), k;
    float fx = x - x0, fy = y - y0;
    int x1 = (x0 + 1) % image->width, y1 = (y0 + 1) % image->height;
    const uint32_t *a, *b;
    x0 = (x0 + image->width) % image->width;
    y0 = (y0 + image->height) % image->height;
    a = image->pixels + (size_t)y0 * image->width;
    b = image->pixels + (size_t)y1 * image->width;
    for (k = 0; k < 3; k++) {
        const int at = 16 - 8 * k;      /* red, green, blue */
#define PART(pixel) ((float)((pixel) >> at & 255))
        rgb[k] = (PART(a[x0]) * (1 - fx) + PART(a[x1]) * fx) * (1 - fy) + (PART(b[x0]) * (1 - fx) + PART(b[x1]) * fx) * fy;
#undef PART
    }
}

static int draw_model(Model *m, float yaw, float pitch, float roll, Dot *dots)
{
    const float degree = 3.14159265f / 180, light[3] = {-0.40f, 0.70f, 0.60f};
    float cy = cosf(yaw * degree), sy = sinf(yaw * degree), cp = cosf(pitch * degree), sp = sinf(pitch * degree);
    float cr = cosf(roll * degree), sr = sinf(roll * degree), low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f};
    float scale, deep;
    int i, k, x, y;
    for (i = 0; i < m->point_count; i++) {
        float *turn[2] = {m->points[i].p, m->points[i].n};
        for (k = 0; k < 2; k++) {
            float *t = turn[k], a = cy * t[0] + sy * t[2], c = -sy * t[0] + cy * t[2], b = cp * t[1] - sp * c;
            t[2] = sp * t[1] + cp * c;
            t[0] = cr * a - sr * b;
            t[1] = sr * a + cr * b;
        }
    }
    for (i = 0; i < m->triangle_count * 3; i++) {       /* not the points of what is left out */
        const float *p = m->points[m->triangles[i / 3].corner[i % 3]].p;
        for (k = 0; k < 3; k++) {
            if (p[k] < low[k]) low[k] = p[k];
            if (p[k] > high[k]) high[k] = p[k];
        }
    }
    deep = high[2] - low[2];
    if (!(high[0] > low[0] && high[1] > low[1])) return 0;
    scale = (WIDE - 6.0f * FINE) / (high[0] - low[0]);
    if (scale > (HIGH - 6.0f * FINE) / (high[1] - low[1])) scale = (HIGH - 6.0f * FINE) / (high[1] - low[1]);
    for (i = 0; i < m->point_count; i++) {
        float *p = m->points[i].p;
        p[0] = WIDE / 2.0f + (p[0] - (low[0] + high[0]) / 2) * scale;
        p[1] = HIGH / 2.0f - (p[1] - (low[1] + high[1]) / 2) * scale;
        p[2] = 1 + (p[2] - low[2]) / (deep > 0 ? deep : 1);                      /* 1 to 2, the nearest largest */
    }
    memset(dots, 0, sizeof *dots * WIDE * HIGH);
    for (i = 0; i < m->triangle_count; i++) {
        const Triangle *t = &m->triangles[i];
        const Point *a = &m->points[t->corner[0]], *b = &m->points[t->corner[1]], *c = &m->points[t->corner[2]];
        float area = (b->p[0] - a->p[0]) * (c->p[1] - a->p[1]) - (c->p[0] - a->p[0]) * (b->p[1] - a->p[1]);
        float left = fminf(a->p[0], fminf(b->p[0], c->p[0])), right = fmaxf(a->p[0], fmaxf(b->p[0], c->p[0]));
        float top = fminf(a->p[1], fminf(b->p[1], c->p[1])), bottom = fmaxf(a->p[1], fmaxf(b->p[1], c->p[1]));
        if (fabsf(area) < 1e-4f) continue;
        for (y = (int)top; y <= (int)bottom && y < HIGH; y++)
            for (x = (int)left; x <= (int)right && x < WIDE; x++) {
                Dot *dot = &dots[y * WIDE + x];
                float px = x + 0.5f - a->p[0], py = y + 0.5f - a->p[1], n[3], length, shine;
                float wb = (px * (c->p[1] - a->p[1]) - (c->p[0] - a->p[0]) * py) / area;
                float wc = ((b->p[0] - a->p[0]) * py - px * (b->p[1] - a->p[1])) / area, wa = 1 - wb - wc, depth;
                if (wa < 0 || wb < 0 || wc < 0) continue;
                depth = wa * a->p[2] + wb * b->p[2] + wc * c->p[2];
                if (depth <= dot->depth) continue;
                dot->depth = depth;
                for (k = 0; k < 3; k++) n[k] = wa * a->n[k] + wb * b->n[k] + wc * c->n[k];
                length = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                shine = length > 1e-6f ? (n[0] * light[0] + n[1] * light[1] + n[2] * light[2]) / length : 0;
                sample(&m->images[t->image], wa * a->u + wb * b->u + wc * c->u, wa * a->v + wb * b->v + wc * c->v, dot->rgb);
                for (k = 0; k < 3; k++) dot->rgb[k] = 14 + dot->rgb[k] * (0.85f + 1.0f * (shine > 0 ? shine : 0));
            }
    }
    return 1;
}

/* The dots averaged into the picture's place in the atlas, with a thin light
 * rim (the guns are dark and so is the wheel), and again pale and without
 * colour. */
static void place(uint32_t *atlas, int id, const Dot *dots)
{
    static float cover[WHEEL_PICTURE_HEIGHT][WHEEL_PICTURE_WIDTH];
    int x, y, i, k, left, top, grey_left, grey_top;
    weapon_wheel_picture_place(id, 0, &left, &top);
    weapon_wheel_picture_place(id, 1, &grey_left, &grey_top);
    for (y = 0; y < WHEEL_PICTURE_HEIGHT; y++)
        for (x = 0; x < WHEEL_PICTURE_WIDTH; x++) {
            int on = 0;
            for (i = 0; i < FINE * FINE; i++) on += dots[(y * FINE + i / FINE) * WIDE + x * FINE + i % FINE].depth > 0;
            cover[y][x] = (float)on / (FINE * FINE);
        }
    for (y = 0; y < WHEEL_PICTURE_HEIGHT; y++)
        for (x = 0; x < WHEEL_PICTURE_WIDTH; x++) {
            float rgb[3] = {0, 0, 0}, on = cover[y][x], rim = 0, alpha, grey;
            uint32_t a, c[3], g;
            for (i = 0; i < FINE * FINE; i++) {
                const Dot *dot = &dots[(y * FINE + i / FINE) * WIDE + x * FINE + i % FINE];
                if (dot->depth > 0) for (k = 0; k < 3; k++) rgb[k] += fminf(dot->rgb[k], 255) / (FINE * FINE);
            }
            for (i = 0; i < 25; i++) {
                int dx = i % 5 - 2, dy = i / 5 - 2, xx = x + dx, yy = y + dy;
                float near = dx * dx + dy * dy <= 2 ? 1.0f : dx * dx + dy * dy <= 5 ? 0.45f : 0.0f;
                if (xx >= 0 && yy >= 0 && xx < WHEEL_PICTURE_WIDTH && yy < WHEEL_PICTURE_HEIGHT)
                    rim = fmaxf(rim, near * cover[yy][xx]);
            }
            rim *= 0.55f * (1 - on);
            alpha = on + rim;
            for (k = 0; k < 3; k++) rgb[k] = alpha > 0 ? (rgb[k] + rim * 175) / alpha : 175;
            grey = 0.30f * rgb[0] + 0.59f * rgb[1] + 0.11f * rgb[2];
            a = (uint32_t)(alpha * 255 + 0.5f);
            for (k = 0; k < 3; k++) c[k] = (uint32_t)(rgb[k] + 0.5f);
            g = (uint32_t)(38 + 217 * powf(grey / 255, 0.62f) + 0.5f);
            atlas[(top + y) * WHEEL_ATLAS_WIDTH + left + x] = a << 24 | c[0] << 16 | c[1] << 8 | c[2];
            atlas[(grey_top + y) * WHEEL_ATLAS_WIDTH + grey_left + x] = a << 24 | g << 16 | g << 8 | g;
        }
}

static uint32_t draw_weapons(uint32_t *atlas, WheelRead read, void *context)
{
    Model *model = (Model *)malloc(sizeof *model);
    Dot *dots = (Dot *)malloc(sizeof *dots * WIDE * HIGH);
    uint32_t drawn = 0;
    int id, i;
    for (id = 1; model && dots && id <= WHEEL_MAX; id++) {
        if (load_model(read, context, k_models[id].name, model) &&
                (id != DOUBLE_COLT || make_pair(model, k_second_colt)) &&
                draw_model(model, k_models[id].yaw, k_models[id].pitch, k_models[id].roll, dots)) {
            place(atlas, id, dots);
            drawn |= 1u << id;
        }
        for (i = 0; i < model->image_count; i++) free(model->images[i].pixels);
    }
    free(model);
    free(dots);
    return drawn;
}

int weapon_wheel_load(uint32_t *atlas, WheelRead read, void *context, uint32_t *drawn)
{
    int width = 0, height = 0, y, ok = 0;
    uint32_t *letters = load_picture(read, context, "Fonts\\Standard.tex", &width, &height);
    uint8_t *font = NULL;
    size_t size;
    if (letters && width == WHEEL_FONT_WIDTH && height == WHEEL_FONT_HEIGHT &&
            read(context, "Fonts\\Standard.fnt", &font, &size)) {
        for (y = 0; y < height; y++) memcpy(atlas + y * WHEEL_ATLAS_WIDTH, letters + y * width, (size_t)width * 4);
        ok = weapon_wheel_font(atlas, font, size);
    }
    free(letters);
    free(font);
    if (!ok) return 0;
    *drawn = draw_weapons(atlas, read, context);
    weapon_wheel_use_pictures(atlas, *drawn);
    return 1;
}
