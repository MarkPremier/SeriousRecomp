/* What the game's own files use of Windows, for the Linux build: the toolkit's
 * layer (platform/win32_compat.h) and what that has not -- the settings file,
 * folders, the program's place, key names. On Windows, windows.h. Adapted from
 * Turok Evolution's video_settings_posix.h. */
#ifndef HOST_PLATFORM_H
#define HOST_PLATFORM_H
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#define HOST_SEPARATOR "\\"
#define HOST_SEPARATOR_CHAR '\\'
#else
#include "platform/win32_compat.h"
#include <dirent.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#define HOST_SEPARATOR "/"
#define HOST_SEPARATOR_CHAR '/'
#define __declspec(attribute) HOST_DECLSPEC_##attribute
#define HOST_DECLSPEC_thread _Thread_local
#define HOST_DECLSPEC_noinline __attribute__((noinline))
#define _putenv_s(name, value) setenv((name), (value), 1)
#define _fseeki64(file, offset, origin) fseeko((file), (off_t)(offset), (origin))
#define _strdup strdup
#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif

static inline DWORD host_file_attributes(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0) return INVALID_FILE_ATTRIBUTES;
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}
#define GetFileAttributesA host_file_attributes
#define DeleteFileA(path) (unlink(path) == 0)
#define MoveFileA(from, to) (rename((from), (to)) == 0)
#define CreateDirectoryA(path, security) (mkdir((path), 0755) == 0)

/* The program's own path. */
static inline DWORD host_module_file(void *module, char *out, DWORD size)
{
    ssize_t n = readlink("/proc/self/exe", out, size - 1);
    (void)module;
    if (n < 0) n = 0;
    out[n] = 0;
    return (DWORD)n;
}
#define GetModuleFileNameA host_module_file

/* A folder's entries: "<folder>/" and a star (no other pattern is asked for). */
typedef struct WIN32_FIND_DATAA { DWORD dwFileAttributes; char cFileName[MAX_PATH]; } WIN32_FIND_DATAA;
typedef struct HostSearch { DIR *dir; char folder[1024]; } HostSearch;
static inline BOOL host_find_next(HANDLE handle, WIN32_FIND_DATAA *found)
{
    HostSearch *search = (HostSearch *)handle;
    struct dirent *entry;
    char path[2048];
    while ((entry = readdir(search->dir)) != NULL) {
        if (strlen(entry->d_name) >= sizeof found->cFileName) continue;
        snprintf(found->cFileName, sizeof found->cFileName, "%s", entry->d_name);
        snprintf(path, sizeof path, "%s/%s", search->folder, entry->d_name);
        found->dwFileAttributes = host_file_attributes(path);
        if (found->dwFileAttributes != INVALID_FILE_ATTRIBUTES) return TRUE;    /* else a dead link */
    }
    return FALSE;
}
static inline BOOL host_find_close(HANDLE handle)
{
    closedir(((HostSearch *)handle)->dir);
    free(handle);
    return TRUE;
}
static inline HANDLE host_find_first(const char *pattern, WIN32_FIND_DATAA *found)
{
    HostSearch *search = (HostSearch *)malloc(sizeof *search);
    char *slash;
    if (!search) return INVALID_HANDLE_VALUE;
    snprintf(search->folder, sizeof search->folder, "%s", pattern);
    if ((slash = strrchr(search->folder, '/')) != NULL) *slash = 0;
    if (!(search->dir = opendir(search->folder))) { free(search); return INVALID_HANDLE_VALUE; }
    if (host_find_next((HANDLE)search, found)) return (HANDLE)search;
    host_find_close((HANDLE)search);
    return INVALID_HANDLE_VALUE;
}
#define FindFirstFileA host_find_first
#define FindNextFileA host_find_next
#define FindClose host_find_close

/* ── The monitor (a file that asks defines HOST_MONITOR first) ── */
#ifdef HOST_MONITOR
#include <SDL.h>
#ifndef ENUM_CURRENT_SETTINGS
#define ENUM_CURRENT_SETTINGS ((DWORD)-1)
#endif
typedef struct { DWORD dmSize, dmPelsWidth, dmPelsHeight, dmDisplayFrequency; } DEVMODEA;

/* The first display's current mode; FALSE until SDL's video is up (the
 * caller then falls back to 4:3 and 59.94 Hz, as on a failed Windows call). */
static inline BOOL host_EnumDisplaySettingsA(const char *device, DWORD mode_number, DEVMODEA *mode)
{
    SDL_DisplayMode display;
    (void)device; (void)mode_number;
    if (!SDL_WasInit(SDL_INIT_VIDEO) || SDL_GetCurrentDisplayMode(0, &display) != 0) return FALSE;
    mode->dmPelsWidth = (DWORD)display.w;
    mode->dmPelsHeight = (DWORD)display.h;
    mode->dmDisplayFrequency = display.refresh_rate > 0 ? (DWORD)display.refresh_rate : 0;
    return TRUE;
}
#define EnumDisplaySettingsA host_EnumDisplaySettingsA
#endif

/* ── The settings file ───────────────────────────────────────── */

/* The file's text, NUL-terminated (an empty string when it does not exist);
 * NULL only when out of memory. */
static inline char *host_ini_read(const char *file)
{
    FILE *f = fopen(file, "rb");
    long size;
    char *text;
    if (!f) return calloc(1, 1);
    if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) size = 0;
    text = malloc((size_t)size + 1);
    if (text) text[fread(text, 1, (size_t)size, f)] = 0;
    fclose(f);
    return text;
}

/* The trimmed [section] name or key of a line [start, end): its bounds. */
static inline void host_ini_trim(const char **start, const char **end)
{
    while (*start < *end && (**start == ' ' || **start == '\t')) (*start)++;
    while (*end > *start && ((*end)[-1] == ' ' || (*end)[-1] == '\t' || (*end)[-1] == '\r')) (*end)--;
}

static inline int host_ini_is(const char *start, const char *end, const char *name)
{
    size_t length = strlen(name);
    return (size_t)(end - start) == length && !strncasecmp(start, name, length);
}

/* Find `key` in `section`: the value's bounds, and where the section's last
 * line ends (for an insert; NULL when the section is missing). */
static inline int host_ini_find(const char *text, const char *section, const char *key,
                              const char **value, const char **value_end,
                              const char **line, const char **line_end, const char **section_end)
{
    const char *p = text;
    int inside = 0;
    *section_end = NULL;
    while (*p) {
        const char *start = p, *end = strchr(p, '\n'), *a, *b;
        if (!end) end = p + strlen(p);
        p = *end ? end + 1 : end;
        a = start; b = end;
        host_ini_trim(&a, &b);
        if (a < b && *a == '[') {
            const char *close = memchr(a, ']', (size_t)(b - a));
            if (close) {
                const char *n = a + 1, *m = close;
                host_ini_trim(&n, &m);
                inside = host_ini_is(n, m, section);
                if (inside) *section_end = p;
            }
            continue;
        }
        if (!inside) continue;
        *section_end = p;
        if (a == b || *a == ';' || *a == '#') continue;
        {
            const char *equals = memchr(a, '=', (size_t)(b - a)), *k = a, *ke;
            if (!equals) continue;
            ke = equals;
            host_ini_trim(&k, &ke);
            if (!key || !host_ini_is(k, ke, key)) continue;
            *value = equals + 1; *value_end = b;
            host_ini_trim(value, value_end);
            *line = start; *line_end = p;
            return 1;
        }
    }
    return 0;
}

static inline DWORD host_GetPrivateProfileStringA(const char *section, const char *key, const char *fallback,
                                                char *out, DWORD size, const char *file)
{
    char *text;
    const char *value, *value_end, *line, *line_end, *section_end;
    size_t length;
    if (!out || !size) return 0;
    text = host_ini_read(file);
    if (text && section && key &&
        host_ini_find(text, section, key, &value, &value_end, &line, &line_end, &section_end)) {
        length = (size_t)(value_end - value);
        if (length >= size) length = size - 1;
        memcpy(out, value, length);
    } else {
        length = fallback ? strlen(fallback) : 0;
        if (length >= size) length = size - 1;
        if (length) memcpy(out, fallback, length);
    }
    out[length] = 0;
    free(text);
    return (DWORD)length;
}
#define GetPrivateProfileStringA host_GetPrivateProfileStringA

/* Set (or, with a NULL value, remove) `key` in `section`, writing the file
 * through a temporary beside it so a crash never leaves half a file. */
static inline BOOL host_WritePrivateProfileStringA(const char *section, const char *key, const char *value,
                                                 const char *file)
{
    char *text = host_ini_read(file), *temp;
    const char *v, *ve, *line = NULL, *line_end = NULL, *section_end = NULL;
    FILE *f;
    int found, ok;
    size_t temp_size;
    if (!text || !section || !key) { free(text); return FALSE; }
    found = host_ini_find(text, section, key, &v, &ve, &line, &line_end, &section_end);
    temp_size = strlen(file) + sizeof ".tmp";
    temp = malloc(temp_size);
    if (!temp) { free(text); return FALSE; }
    snprintf(temp, temp_size, "%s.tmp", file);
    f = fopen(temp, "wb");
    if (!f) { free(temp); free(text); return FALSE; }
    if (found) {
        fwrite(text, 1, (size_t)(line - text), f);
        if (value) fprintf(f, "%s=%s\n", key, value);
        fputs(line_end, f);
    } else if (!value) {
        fputs(text, f);
    } else if (section_end) {
        fwrite(text, 1, (size_t)(section_end - text), f);
        if (section_end > text && section_end[-1] != '\n') fputc('\n', f);
        fprintf(f, "%s=%s\n", key, value);
        fputs(section_end, f);
    } else {
        size_t length = strlen(text);
        fputs(text, f);
        if (length && text[length - 1] != '\n') fputc('\n', f);
        fprintf(f, "[%s]\n%s=%s\n", section, key, value);
    }
    ok = fflush(f) == 0 && !ferror(f);
    ok = fclose(f) == 0 && ok;
    ok = ok && rename(temp, file) == 0;
    if (!ok) unlink(temp);
    free(temp);
    free(text);
    return ok;
}
#define WritePrivateProfileStringA host_WritePrivateProfileStringA

static inline UINT host_GetPrivateProfileIntA(const char *section, const char *key, int fallback, const char *file)
{
    char text[32];
    if (!host_GetPrivateProfileStringA(section, key, "", text, sizeof text, file)) return (UINT)fallback;
    return (UINT)strtol(text, NULL, 10);
}
#define GetPrivateProfileIntA host_GetPrivateProfileIntA
#endif
#endif
