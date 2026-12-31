/* The weapon wheel's picture: what a direction chooses, what is drawn, and the
 * readers of the game's archive, font, textures and models -- on files made
 * here, whole and cut short anywhere. No file of the game is used. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gro_files.h"
#include "weapon_wheel.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

typedef struct Out { uint8_t data[400000]; size_t size; } Out;
static void bytes(Out *o, const void *data, size_t size) { CHECK(o->size + size <= sizeof o->data); memcpy(o->data + o->size, data, size); o->size += size; }
static void u32(Out *o, uint32_t v) { uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; bytes(o, b, 4); }
static void u16(Out *o, uint32_t v) { uint8_t b[2] = {(uint8_t)v, (uint8_t)(v >> 8)}; bytes(o, b, 2); }
static void f32(Out *o, float f) { uint32_t v; memcpy(&v, &f, 4); u32(o, v); }
static void name(Out *o, const char *s) { u32(o, (uint32_t)strlen(s)); bytes(o, s, strlen(s)); }

static Out font, letters, skin, mesh, model;
static size_t cut = (size_t)-1;         /* the mesh ends here */
static int have_font = 1;
static int read_file(void *context, const char *path, uint8_t **data, size_t *size)
{
    const Out *from = NULL;
    size_t length;
    (void)context;
    if (have_font && !strcmp(path, "Fonts\\Standard.fnt")) from = &font;
    else if (!strcmp(path, "Fonts\\Standard.tex")) from = &letters;
    else if (!strcmp(path, "Models\\Weapons\\Knife\\Knife_Item.bmc") || !strcmp(path, "Models\\Weapons\\Colt\\Colt_Item.bmc")) from = &model;
    else if (!strcmp(path, "a.bm")) from = &mesh;
    else if (!strcmp(path, "a.tex")) from = &skin;
    if (!from) return 0;
    length = from == &mesh && cut < from->size ? cut : from->size;
    if (!(*data = malloc(length ? length : 1))) return 0;
    memcpy(*data, from->data, length);       /* its own size: a read past it is the sanitizer's or the heap's to see */
    *size = length;
    return 1;
}

static void texture(Out *o, uint32_t side, int alpha)
{
    uint32_t i, n = side / 4 * (side / 4);
    o->size = 0;
    bytes(o, "TVER", 4); u32(o, 4); bytes(o, "TDAT", 4); u32(o, 4); u32(o, side * 2); u32(o, side * 2); u32(o, 1);
    u32(o, 1); u32(o, 1); bytes(o, "FRMC", 4); u32(o, n * (alpha ? 16 : 8) + 100); u32(o, n * (alpha ? 16 : 8));
    for (i = 0; i < n; i++) {
        if (alpha) { u16(o, 0x00FF); u16(o, 0); u32(o, 0); }
        u16(o, 0xF800); u16(o, 0); u32(o, 0);                  /* red */
    }
}

static void files(void)
{
    static const float square[4][3] = {{0, 0, 0}, {0, 0, -2}, {0, 1, -2}, {0, 1, 0}};
    static const uint16_t corners[6] = {0, 1, 2, 0, 2, 3};
    int i, k, s;
    font.size = 0;
    bytes(&font, "FONN", 4); u32(&font, 2); u32(&font, 0); u32(&font, 0); bytes(&font, "DFNM", 4); name(&font, "Fonts\\Standard.tex");
    u32(&font, 34); u32(&font, 42);
    for (i = 0; i < 256; i++) { u32(&font, (uint32_t)(i % 15) * 34); u32(&font, (uint32_t)(i / 32) * 43); u32(&font, 0); u32(&font, 20); }
    texture(&letters, 512, 1);
    texture(&skin, 16, 0);
    mesh.size = 0;
    bytes(&mesh, "MESH", 4); u32(&mesh, 16); u32(&mesh, 0); u32(&mesh, 1);
    u32(&mesh, 8); u32(&mesh, 1); u32(&mesh, 3); u32(&mesh, 0); u32(&mesh, 0); u32(&mesh, 8); name(&mesh, "x.am"); f32(&mesh, 5); u32(&mesh, 0);
    for (i = 0; i < 8; i++) for (k = 0; k < 3; k++) f32(&mesh, square[i % 4][k] * (i < 4 ? 1.0f : 50.0f));
    for (i = 0; i < 8; i++) for (k = 0; k < 3; k++) f32(&mesh, k == 0);
    name(&mesh, "uv"); for (i = 0; i < 8; i++) { f32(&mesh, 0.5f); f32(&mesh, 0.5f); }
    /* The gun, its flash 50 times as large, and an effect without a texture. */
    for (s = 0; s < 3; s++) {
        name(&mesh, "part"); u32(&mesh, 0); u32(&mesh, s ? 4 : 0); u32(&mesh, 4); u32(&mesh, 2);
        for (i = 0; i < 6; i++) u16(&mesh, corners[i]);
        u32(&mesh, 1); bytes(&mesh, "", 1); u32(&mesh, 1);
        u32(&mesh, 1); u32(&mesh, 1); u32(&mesh, 1); u32(&mesh, 0);
        name(&mesh, s == 1 ? "Shaders\\Add.sha" : "Shaders\\Base.sha"); name(&mesh, s == 2 ? "Effect" : "Body"); u32(&mesh, 0); u32(&mesh, ~0u); u32(&mesh, 0);
    }
    model.size = 0;
    bytes(&model, "MISFDFNM", 8); name(&model, "x"); bytes(&model, "MESHDFNM", 8); name(&model, "a.bm");
    bytes(&model, "TITXDFNM", 8); name(&model, "a.tex"); name(&model, "Body"); bytes(&model, "TITXDFNM", 8); name(&model, "none.tex"); name(&model, "Shine");
}

static uint32_t atlas[WHEEL_ATLAS_WIDTH * WHEEL_ATLAS_HEIGHT];
static float out[WHEEL_VERTICES * WHEEL_FLOATS + 1];

static void test_pick(void)
{
    int i;
    CHECK(weapon_wheel_pick(0, -1, 1, 0) == -1);
    CHECK(weapon_wheel_pick(5, -1, 0.1f, 0.1f) == -1 && weapon_wheel_pick(5, 3, 0.1f, 0.1f) == 3);
    CHECK(weapon_wheel_pick(4, -1, 0, 1) == 0 && weapon_wheel_pick(4, -1, 1, 0) == 1);
    CHECK(weapon_wheel_pick(4, -1, 0, -1) == 2 && weapon_wheel_pick(4, -1, -1, 0) == 3);
    CHECK(weapon_wheel_pick(3, 7, 0, 0) == -1);                /* the list became shorter */
    for (i = 0; i < 15; i++) {
        const float at = 6.2831853f * (float)i / 15;
        CHECK(weapon_wheel_pick(15, (i + 7) % 15, sinf(at), cosf(at)) == i);
    }
    CHECK(weapon_wheel_pick(4, 0, sinf(0.82f), cosf(0.82f)) == 0);   /* a little over the edge */
    CHECK(weapon_wheel_pick(4, -1, sinf(0.82f), cosf(0.82f)) == 1);
}

static void test_build(void)
{
    WheelWeapon list[WHEEL_MAX];
    int n, i, k, count;
    for (i = 0; i < WHEEL_MAX; i++) {
        list[i].id = i + 1;
        list[i].usable = i != 4;
        snprintf(list[i].ammo, sizeof list[i].ammo, i < 3 ? "" : "%d", i * 37);
    }
    out[WHEEL_VERTICES * WHEEL_FLOATS] = 1234;
    CHECK(!weapon_wheel_build(list, 0, -1, -1, 1, 1, out) && !weapon_wheel_build(list, WHEEL_MAX + 1, -1, -1, 1, 1, out));
    for (n = 1; n <= WHEEL_MAX; n++) {
        count = weapon_wheel_build(list, n, n - 1, 0, 1, 1, out);
        CHECK(count > 0 && count % 3 == 0 && count < WHEEL_VERTICES);
        for (i = 0; i < count; i++) {
            const float *v = out + i * WHEEL_FLOATS;
            for (k = 0; k < WHEEL_FLOATS; k++) CHECK(isfinite(v[k]));
            CHECK(v[0] * v[0] + v[1] * v[1] < 0.25f && v[2] >= 0 && v[2] <= 1 && v[3] >= 0 && v[3] <= 1);   /* on the screen */
        }
    }
    CHECK(out[WHEEL_VERTICES * WHEEL_FLOATS] == 1234);
    count = weapon_wheel_build(list, 5, -1, 0, 0, 0, out);
    for (i = 0; i < count; i++) CHECK(out[i * WHEEL_FLOATS + 7] == 0);     /* not faded in yet */
}

static void test_load(void)
{
    uint32_t drawn = 99, middle;
    int left, top, x, y, wide = 0;
    size_t i;
    files();
    have_font = 0;
    CHECK(!weapon_wheel_load(atlas, read_file, NULL, &drawn));
    CHECK(!weapon_wheel_build(&(WheelWeapon){1, 1, ""}, 1, 0, 0, 1, 1, out));
    have_font = 1;
    CHECK(weapon_wheel_load(atlas, read_file, NULL, &drawn) && drawn == (1u << 1 | 1u << 2 | 1u << 3));
    weapon_wheel_picture_place(2, 0, &left, &top);
    middle = atlas[(top + WHEEL_PICTURE_HEIGHT / 2) * WHEEL_ATLAS_WIDTH + left + WHEEL_PICTURE_WIDTH / 2];
    CHECK(middle >> 24 == 255 && (middle >> 16 & 255) > 150 && (middle & 255) < 40);       /* red */
    for (x = 0; x < WHEEL_PICTURE_WIDTH; x++)
        for (y = 0; y < WHEEL_PICTURE_HEIGHT; y++)
            if (atlas[(top + y) * WHEEL_ATLAS_WIDTH + left + x] >> 24 == 255) { wide++; break; }
    CHECK(wide > WHEEL_PICTURE_WIDTH - 12);                    /* fitted to the gun, not to its flash */
    weapon_wheel_picture_place(2, 1, &left, &top);
    middle = atlas[(top + WHEEL_PICTURE_HEIGHT / 2) * WHEEL_ATLAS_WIDTH + left + WHEEL_PICTURE_WIDTH / 2];
    CHECK((middle >> 16 & 255) == (middle & 255) && (middle >> 8 & 255) == (middle & 255));
    test_build();
    /* A mesh cut short anywhere is a weapon without a picture, and no more. */
    for (cut = 0; cut < mesh.size; cut += cut < 120 ? 1 : 7) {
        CHECK(weapon_wheel_load(atlas, read_file, NULL, &drawn));
        CHECK(!drawn);
    }
    cut = (size_t)-1;
    /* And one with any number in it wrong is drawn or not, and harms nothing. */
    for (i = 4; i + 4 <= mesh.size; i += 4) {
        uint8_t kept[4];
        memcpy(kept, mesh.data + i, 4);
        memset(mesh.data + i, 0xFF, 4);
        CHECK(weapon_wheel_load(atlas, read_file, NULL, &drawn));
        mesh.data[i + 1] = mesh.data[i + 2] = mesh.data[i + 3] = 0;
        CHECK(weapon_wheel_load(atlas, read_file, NULL, &drawn));
        memcpy(mesh.data + i, kept, 4);
    }
}

static void entry(Out *zip, Out *directory, const char *path, uint32_t method, const void *data, uint32_t packed, uint32_t whole)
{
    const uint32_t at = (uint32_t)zip->size, length = (uint32_t)strlen(path);
    u32(zip, 0x04034B50); u16(zip, 20); u16(zip, 0); u16(zip, method); u32(zip, 0); u32(zip, 0); u32(zip, packed); u32(zip, whole);
    u16(zip, length); u16(zip, 3); bytes(zip, path, length); bytes(zip, "abc", 3); bytes(zip, data, packed);
    u32(directory, 0x02014B50); u16(directory, 20); u16(directory, 20); u16(directory, 0); u16(directory, method); u32(directory, 0);
    u32(directory, 0); u32(directory, packed); u32(directory, whole); u16(directory, length); u16(directory, 2); u16(directory, 1);
    u16(directory, 0); u16(directory, 0); u32(directory, 0); u32(directory, at); bytes(directory, path, length); bytes(directory, "xyz", 3);
}

static void test_archive(void)
{
    static const uint8_t packed[] = {0x4B, 0x4C, 0x4A, 0x4E, 0x49, 0x4D, 0x4B, 0x44, 0x22, 0x01};   /* abcdefabcdefabcdef */
    static Out zip, directory;
    const char *path = "weapon_wheel_test.gro";
    uint8_t *data;
    size_t size, at;
    GroFile *gro;
    FILE *file;
    entry(&zip, &directory, "Models/One.txt", 0, "plain", 5, 5);
    entry(&zip, &directory, "Fonts\\Two.txt", 8, packed, sizeof packed, 18);
    entry(&zip, &directory, "Bad.txt", 8, "\xFF\xFF\xFF", 3, 40);
    at = zip.size;
    bytes(&zip, directory.data, directory.size);
    u32(&zip, 0x06054B50); u16(&zip, 0); u16(&zip, 0); u16(&zip, 3); u16(&zip, 3); u32(&zip, (uint32_t)directory.size); u32(&zip, (uint32_t)at); u16(&zip, 0);
    CHECK(!gro_open("weapon_wheel_test.none"));
    CHECK((file = fopen(path, "wb")) != NULL && fwrite(zip.data, 1, zip.size, file) == zip.size && !fclose(file));
    CHECK((gro = gro_open(path)) != NULL);
    CHECK(gro_read(gro, "models\\ONE.txt", &data, &size) && size == 5 && !memcmp(data, "plain", 5)); free(data);
    CHECK(gro_read(gro, "Fonts/two.txt", &data, &size) && size == 18 && !memcmp(data, "abcdefabcdefabcdef", 18)); free(data);
    CHECK(!gro_read(gro, "Bad.txt", &data, &size) && !gro_read(gro, "Models/One", &data, &size) && !data);
    gro_close(gro);
    CHECK((file = fopen(path, "wb")) != NULL && fwrite(zip.data, 1, zip.size - 1, file) == zip.size - 1 && !fclose(file));
    CHECK(!gro_open(path));
    remove(path);
}

int main(void)
{
    test_pick();
    test_archive();
    test_load();
    puts("Weapon wheel: choosing, drawing, and the archive's, font's and models' readers passed");
    return 0;
}
