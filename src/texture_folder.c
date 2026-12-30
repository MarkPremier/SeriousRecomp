/* Custom textures.
 *
 * The renderer knows each of the game's pictures by a hash of its bytes. With
 * "Export" chosen it writes those it draws as texture_export\\<hash>_<w>x<h>.png;
 * a PNG or DDS put in the folder "textures" (or a folder in it) under the same
 * name, at any size, is drawn in that one's place with "Custom" chosen. Only
 * the hash counts: what follows it in the name is the player's own. Nothing of
 * the game's data is changed. */
#include "host_platform.h"
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "texture_folder.h"

extern void nv2a_gpu_set_texture_files(const uint64_t *hashes, const char *const *paths, uint32_t count);
extern void nv2a_gpu_set_texture_export(const char *folder);

typedef struct Found { uint64_t *hashes; char **paths; uint32_t count, room, unknown; } Found;

/* <16 hex digits>[_anything].png or .dds */
static int hash_of(const char *name, uint64_t *hash)
{
    const char *dot = strrchr(name, '.');
    int i;
    if (!dot || (_stricmp(dot, ".png") && _stricmp(dot, ".dds"))) return 0;
    for (*hash = 0, i = 0; i < 16; i++) {
        if (!isxdigit((unsigned char)name[i])) return 0;
        *hash = *hash << 4 | (uint64_t)(isdigit((unsigned char)name[i]) ? name[i] - '0' : tolower((unsigned char)name[i]) - 'a' + 10);
    }
    return !isxdigit((unsigned char)name[16]);
}

static void add(Found *found, uint64_t hash, const char *path)
{
    if (found->count == found->room) {
        uint32_t room = found->room ? found->room * 2 : 256;
        uint64_t *hashes = realloc(found->hashes, room * sizeof *hashes);
        char **paths;
        if (!hashes) return;
        found->hashes = hashes;
        if (!(paths = realloc(found->paths, room * sizeof *paths))) return;
        found->paths = paths;
        found->room = room;
    }
    if ((found->paths[found->count] = _strdup(path)) != NULL) found->hashes[found->count++] = hash;
}

static void look_in(Found *found, const char *folder, int depth)
{
    char path[1024];
    WIN32_FIND_DATAA file;
    HANDLE search;
    if ((size_t)snprintf(path, sizeof path, "%s" HOST_SEPARATOR "*", folder) >= sizeof path) return;
    if ((search = FindFirstFileA(path, &file)) == INVALID_HANDLE_VALUE) return;
    do {
        uint64_t hash;
        if (*file.cFileName == '.' || (size_t)snprintf(path, sizeof path, "%s" HOST_SEPARATOR "%s", folder, file.cFileName) >= sizeof path) continue;
        if (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth < 16) look_in(found, path, depth + 1); }
        else if (hash_of(file.cFileName, &hash)) add(found, hash, path);
        else found->unknown++;
    } while (FindNextFileA(search, &file));
    FindClose(search);
}

void texture_folder_use(const char *folder, int mode)
{
    char path[1024];
    Found found = {0};
    if (mode == TEXTURES_CUSTOM) {
        snprintf(path, sizeof path, "%s" HOST_SEPARATOR "textures", folder);
        look_in(&found, path, 0);
        fprintf(stderr, "[TEXTURES] %s: %u pictures, %u other files\n", path, found.count, found.unknown);
    }
    nv2a_gpu_set_texture_files(found.hashes, (const char *const *)found.paths, found.count);
    while (found.count) free(found.paths[--found.count]);
    free(found.paths);
    free(found.hashes);
    if (mode == TEXTURES_EXPORT) {
        snprintf(path, sizeof path, "%s" HOST_SEPARATOR "texture_export", folder);
        CreateDirectoryA(path, NULL);
        fprintf(stderr, "[TEXTURES] written to %s as they are drawn\n", path);
    }
    nv2a_gpu_set_texture_export(mode == TEXTURES_EXPORT ? path : NULL);
}
