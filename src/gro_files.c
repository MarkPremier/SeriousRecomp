/* The game's archives (gro_files.h). */
#include "host_platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gro_files.h"
#include "kernel/texture_image.h"

#define END_SIZE     22u                 /* the end record, before its comment */
#define ENTRY_SIZE   46u                 /* a file's in the directory, before its name */
#define LOCAL_SIZE   30u                 /* and in front of its data */
#define LARGEST      (64u << 20)         /* no file asked for is near this */

struct GroFile {
    FILE *file;
    uint8_t *directory;
    size_t size;
};

static uint32_t u16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t u32(const uint8_t *p) { return u16(p) | u16(p + 2) << 16; }

static int read_at(FILE *file, uint32_t offset, uint8_t *out, size_t size)
{
    return !_fseeki64(file, (long long)offset, SEEK_SET) && fread(out, 1, size, file) == size;
}

GroFile *gro_open(const char *path)
{
    uint8_t end[END_SIZE];
    GroFile *gro = (GroFile *)calloc(1, sizeof *gro);
    if (!gro) return NULL;
    /* None of the disc's archives has a comment after the end record. */
    if ((gro->file = fopen(path, "rb")) != NULL && !_fseeki64(gro->file, -(long long)END_SIZE, SEEK_END) &&
            fread(end, 1, sizeof end, gro->file) == sizeof end && u32(end) == 0x06054B50u) {
        gro->size = u32(end + 12);
        if (gro->size && gro->size <= LARGEST && (gro->directory = (uint8_t *)malloc(gro->size)) != NULL &&
                read_at(gro->file, u32(end + 16), gro->directory, gro->size)) return gro;
    }
    gro_close(gro);
    return NULL;
}

void gro_close(GroFile *gro)
{
    if (!gro) return;
    if (gro->file) fclose(gro->file);
    free(gro->directory);
    free(gro);
}

static int plain(int c) { return c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? c + 32 : c; }

static int same_name(const uint8_t *entry, const char *name, size_t length)
{
    size_t i;
    for (i = 0; i < length; i++) if (plain(entry[i]) != plain((uint8_t)name[i])) return 0;
    return 1;
}

int gro_read(void *archive, const char *name, uint8_t **data, size_t *size)
{
    GroFile *gro = (GroFile *)archive;
    const size_t length = strlen(name);
    size_t at = 0;
    *data = NULL;
    *size = 0;
    while (gro && gro->size - at >= ENTRY_SIZE) {
        const uint8_t *entry = gro->directory + at;
        const uint32_t method = u16(entry + 10), packed = u32(entry + 20), whole = u32(entry + 24);
        const size_t name_length = u16(entry + 28), all = ENTRY_SIZE + name_length + u16(entry + 30) + u16(entry + 32);
        uint8_t local[LOCAL_SIZE], *raw = NULL, *out = NULL;
        int ok = 0;
        if (u32(entry) != 0x02014B50u || all > gro->size - at) return 0;
        at += all;
        if (name_length != length || !same_name(entry + ENTRY_SIZE, name, length)) continue;
        if (!whole || whole > LARGEST || packed > LARGEST || (method != 0 && method != 8) || (!method && packed != whole) ||
                !read_at(gro->file, u32(entry + 42), local, sizeof local) || u32(local) != 0x04034B50u) return 0;
        raw = (uint8_t *)malloc(packed ? packed : 1);
        out = method ? (uint8_t *)malloc(whole) : raw;
        if (raw && out && !_fseeki64(gro->file, (long long)(u16(local + 26) + u16(local + 28)), SEEK_CUR) &&
                fread(raw, 1, packed, gro->file) == packed)
            ok = !method || texture_image_inflate(raw, packed, out, whole);
        if (method || !ok) free(raw);
        if (!ok) {
            if (method) free(out);
            return 0;
        }
        *data = out;
        *size = whole;
        return 1;
    }
    return 0;
}
