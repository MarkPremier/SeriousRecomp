/**
 * Adapted from Turok Evolution's game_files.c launcher infrastructure.
 * The game's files: where the player's copy of Serious Sam is, and
 * getting it there from a disc image.
 *
 * The recompiled code is the USA release's default.xbe, so the game needs
 * that disc's files: default.xbe and the Main.gro and Movies*.gro archives beside it.
 * They are looked for, in order:
 *
 *   - RECOMP_GAME_DIR, if set;
 *   - the folder serious_sam_settings.ini remembers ([paths] game_dir);
 *   - a "game" folder beside the program;
 *   - a disc image (.iso or .xiso) beside the program, extracted once into
 *     "game";
 *   - the folder the build was made with (main.c's YOUR_GAME_DIR) -- after
 *     the image, so a copy of the program put beside an image uses that
 *     image even on the machine that built it;
 *   - and else the player is asked for the image or the extracted
 *     default.xbe.
 *
 * Every candidate's default.xbe must be the USA release's, by its SHA-1:
 * the code is tied to that executable's addresses. A folder found is
 * remembered, so the question is asked once.
 *
 * Disc images are XDVDFS: 2048-byte sectors, the volume descriptor at sector
 * 32 of the filesystem ("MICROSOFT*XBOX*MEDIA", then the root directory's
 * sector and size). A full image of the disc has the filesystem 0x18300000
 * bytes in (an Xbox game disc of Turok's time); an .xiso, trimmed, at 0. A
 * directory is a binary tree of entries: left and right child offsets in
 * 4-byte units (0 for none), the start sector, the size, attributes (0x10 a
 * directory) and the name.
 */

#include "host_platform.h"
#ifdef _WIN32
#include <commdlg.h>
#include <bcrypt.h>
#else
#include <openssl/evp.h>
#include <sys/statvfs.h>
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game_files.h"

#ifdef _WIN32
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "comdlg32.lib")
#endif

#define USA_XBE_SHA1 "5463f81814860649ce6fae754e34d84b02ed93cb"
#define SECTOR 2048u

static char s_ini_path[MAX_PATH], s_exe_dir[MAX_PATH];

static int file_exists(const char *path)
{
    DWORD attributes = GetFileAttributesA(path);
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

/* SHA-1 of a file, as lower-case hex; 0 if it cannot be read. */
#ifndef _WIN32
static int file_sha1(const char *path, char hex[41])
{
    unsigned char digest[EVP_MAX_MD_SIZE], buffer[65536];
    FILE *file = fopen(path, "rb");
    EVP_MD_CTX *hash = EVP_MD_CTX_new();
    size_t got;
    int ok = file && hash && EVP_DigestInit_ex(hash, EVP_sha1(), NULL), i;
    while (ok && (got = fread(buffer, 1, sizeof buffer, file)) > 0) ok = EVP_DigestUpdate(hash, buffer, got);
    ok = ok && EVP_DigestFinal_ex(hash, digest, NULL);
    EVP_MD_CTX_free(hash);
    if (file) fclose(file);
    for (i = 0; ok && i < 20; i++) snprintf(hex + 2 * i, 3, "%02x", digest[i]);
    return ok;
}
#else
static int file_sha1(const char *path, char hex[41])
{
    BCRYPT_ALG_HANDLE algorithm = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    unsigned char digest[20], buffer[65536];
    FILE *file = fopen(path, "rb");
    size_t got;
    int ok = 0, i;
    if (!file) return 0;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA1_ALGORITHM, NULL, 0) == 0 &&
            BCryptCreateHash(algorithm, &hash, NULL, 0, NULL, 0, 0) == 0) {
        while ((got = fread(buffer, 1, sizeof buffer, file)) > 0) BCryptHashData(hash, buffer, (ULONG)got, 0);
        ok = BCryptFinishHash(hash, digest, sizeof digest, 0) == 0;
    }
    if (hash) BCryptDestroyHash(hash);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    fclose(file);
    for (i = 0; ok && i < 20; i++) snprintf(hex + 2 * i, 3, "%02x", digest[i]);
    return ok;
}
#endif

/* A folder holding the USA disc's files. `say` reports a wrong default.xbe. */
static int usable_dir(const char *dir, int say)
{
    char path[MAX_PATH], hex[41];
    snprintf(path, sizeof path, "%s" HOST_SEPARATOR "Main.gro", dir);
    if (!*dir || !file_exists(path)) return 0;
    snprintf(path, sizeof path, "%s" HOST_SEPARATOR "default.xbe", dir);
    if (!file_exists(path)) return 0;
    if (file_sha1(path, hex) && !strcmp(hex, USA_XBE_SHA1)) return 1;
    fprintf(stderr, "[GAME] %s is not the USA release's default.xbe\n", path);
    if (say)
        MessageBoxA(NULL, "These files are not Serious Sam for the original Xbox, USA release.\n\n"
                    "This build runs that release's default.xbe only (the European and other "
                    "releases differ in their code).", "Serious Sam", MB_ICONWARNING);
    return 0;
}

/* ── Disc images ─────────────────────────────────────────────────── */

typedef struct Image {
    FILE *file;
    uint64_t base;                  /* where the filesystem starts */
    uint64_t total, done;           /* bytes to write, and written */
    HWND progress;
    char status[160];
} Image;

static int image_read(Image *image, uint64_t offset, void *buffer, DWORD size)
{
    return _fseeki64(image->file, (int64_t)(image->base + offset), SEEK_SET) == 0 &&
           fread(buffer, 1, size, image->file) == size;
}

static int image_open(Image *image, const char *path)
{
    static const uint64_t bases[] = {0, 0x18300000ull, 0xFD90000ull, 0x2080000ull};
    char magic[20];
    size_t b;
    memset(image, 0, sizeof *image);
    if (!(image->file = fopen(path, "rb"))) return 0;
    for (b = 0; b < sizeof bases / sizeof *bases; b++) {
        image->base = bases[b];
        if (image_read(image, 32ull * SECTOR, magic, sizeof magic) && !memcmp(magic, "MICROSOFT*XBOX*MEDIA", 20))
            return 1;
    }
    fclose(image->file);
    image->file = NULL;
    return 0;
}

#ifdef _WIN32
static LRESULT CALLBACK progress_proc(HWND window, UINT message, WPARAM w, LPARAM l)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        RECT area;
        HDC dc = BeginPaint(window, &paint);
        Image *image = (Image *)GetWindowLongPtrA(window, GWLP_USERDATA);
        GetClientRect(window, &area);
        FillRect(dc, &area, (HBRUSH)(COLOR_WINDOW + 1));
        if (image) {
            RECT bar = {16, area.bottom - 34, area.right - 16, area.bottom - 18}, filled = bar;
            InflateRect(&area, -16, -12);
            DrawTextA(dc, image->status, -1, &area, DT_LEFT | DT_TOP | DT_WORDBREAK);
            FrameRect(dc, &bar, (HBRUSH)GetStockObject(GRAY_BRUSH));
            if (image->total)
                filled.right = bar.left + (LONG)((bar.right - bar.left) * (double)image->done / (double)image->total);
            FillRect(dc, &filled, (HBRUSH)(COLOR_HIGHLIGHT + 1));
        }
        EndPaint(window, &paint);
        return 0;
    }
    if (message == WM_CLOSE) return 0;      /* runs to the end */
    return DefWindowProcA(window, message, w, l);
}

static void progress_show(Image *image, const char *text)
{
    MSG message;
    if (text) snprintf(image->status, sizeof image->status, "%s", text);
    if (!image->progress) return;
    InvalidateRect(image->progress, NULL, FALSE);
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

static void progress_open(Image *image)
{
    WNDCLASSA kind;
    memset(&kind, 0, sizeof kind);
    kind.lpfnWndProc = progress_proc;
    kind.hInstance = GetModuleHandleA(NULL);
    kind.hCursor = LoadCursorA(NULL, IDC_ARROW);
    kind.lpszClassName = "SeriousSamGameFiles";
    RegisterClassA(&kind);
    image->progress = CreateWindowA("SeriousSamGameFiles", "Serious Sam", WS_CAPTION | WS_VISIBLE,
                                    (GetSystemMetrics(SM_CXSCREEN) - 460) / 2, (GetSystemMetrics(SM_CYSCREEN) - 150) / 2,
                                    460, 150, NULL, NULL, kind.hInstance, NULL);
    if (image->progress) SetWindowLongPtrA(image->progress, GWLP_USERDATA, (LONG_PTR)image);
}

static void progress_close(Image *image) { if (image->progress) DestroyWindow(image->progress); }
static uint64_t free_space(const char *dir)
{
    ULARGE_INTEGER bytes;
    return GetDiskFreeSpaceExA(dir, &bytes, NULL, NULL) ? bytes.QuadPart : UINT64_MAX;
}
/* A new folder beside the program. */
static int make_partial(char *path)
{
    return GetTempFileNameA(s_exe_dir, "ssx", 0, path) != 0 && DeleteFileA(path) && CreateDirectoryA(path, NULL);
}
#else
/* In the terminal: a line, and each tenth done. */
static void progress_open(Image *image) { (void)image; }
static void progress_close(Image *image) { (void)image; }
static void progress_show(Image *image, const char *text)
{
    static int shown;
    int tenths = image->total ? (int)(image->done * 10 / image->total) : 0;
    if (text) { fprintf(stderr, "[GAME] %s\n", text); shown = 0; }
    if (tenths > shown) fprintf(stderr, "[GAME] %d%%\n", (shown = tenths) * 10);
}
static uint64_t free_space(const char *dir)
{
    struct statvfs space;
    return statvfs(dir, &space) == 0 ? (uint64_t)space.f_bavail * space.f_frsize : UINT64_MAX;
}
static int make_partial(char *path)
{
    snprintf(path, MAX_PATH, "%s/ssxXXXXXX", s_exe_dir);
    return mkdtemp(path) != NULL && chmod(path, 0755) == 0;
}
#endif

/* One directory's table, read whole. */
static uint8_t *read_table(Image *image, uint32_t sector, uint32_t size)
{
    uint32_t bytes = (size + SECTOR - 1) / SECTOR * SECTOR;
    uint8_t *table;
    if (!size || size > 64u * 1024 * 1024) return NULL;
    table = (uint8_t *)malloc(bytes);
    if (table && !image_read(image, (uint64_t)sector * SECTOR, table, bytes)) { free(table); table = NULL; }
    return table;
}

/* Each entry of a directory's tree, in order; `out` NULL only sums sizes. */
static int walk(Image *image, const uint8_t *table, uint32_t size, uint32_t offset, int depth, const char *out);

static int copy_file(Image *image, uint32_t sector, uint32_t size, const char *path)
{
    static uint8_t buffer[1u << 20];
    uint64_t left = size, at = (uint64_t)sector * SECTOR;
    FILE *file = fopen(path, "wb");
    if (!file) return 0;
    while (left) {
        DWORD chunk = (DWORD)(left < sizeof buffer ? left : sizeof buffer);
        if (!image_read(image, at, buffer, chunk) || fwrite(buffer, 1, chunk, file) != chunk) {
            fclose(file);
            return 0;
        }
        left -= chunk; at += chunk; image->done += chunk;
        progress_show(image, NULL);
    }
    return fclose(file) == 0;
}

static int walk(Image *image, const uint8_t *table, uint32_t size, uint32_t offset, int depth, const char *out)
{
    uint16_t left, right;
    uint32_t sector, bytes;
    uint8_t attributes, length;
    char name[256], path[MAX_PATH];
    size_t i;
    if (depth > 64 || offset + 14 > size) return 0;
    memcpy(&left, table + offset, 2);
    memcpy(&right, table + offset + 2, 2);
    if (left == 0xFFFF) return 1;                   /* padding: no entry */
    memcpy(&sector, table + offset + 4, 4);
    memcpy(&bytes, table + offset + 8, 4);
    attributes = table[offset + 12];
    length = table[offset + 13];
    if (offset + 14 + length > size || !length) return 0;
    memcpy(name, table + offset + 14, length);
    name[length] = 0;
    /* A name is one path part, nothing that climbs out of the folder. */
    for (i = 0; i < length; i++)
        if (name[i] == '\\' || name[i] == '/' || name[i] == ':' || (unsigned char)name[i] < 32) return 0;
    if (!strcmp(name, ".") || !strcmp(name, "..")) return 0;
    if (left && !walk(image, table, size, left * 4u, depth + 1, out)) return 0;
    if (out) snprintf(path, sizeof path, "%s" HOST_SEPARATOR "%s", out, name);
    if (attributes & 0x10) {
        uint8_t *sub = read_table(image, sector, bytes);
        int ok = bytes == 0 || sub != NULL;
        if (!ok) fprintf(stderr, "[GAME] could not read directory %s (%u bytes at sector %u)\n", name, bytes, sector);
        if (ok && out && !CreateDirectoryA(path, NULL) && GetFileAttributesA(path) != FILE_ATTRIBUTE_DIRECTORY) ok = 0;
        if (ok && sub) ok = walk(image, sub, bytes, 0, depth + 1, out ? path : NULL);
        free(sub);
        if (!ok) return 0;
    } else if (out) {
        if (!copy_file(image, sector, bytes, path)) return 0;
    } else {
        image->total += bytes;
    }
    if (right && !walk(image, table, size, right * 4u, depth + 1, out)) return 0;
    return 1;
}

/* The image's files into `dir` (made here; through a unique temporary folder, so an
 * extraction cut short is never taken for a finished one). */
static int extract_image(const char *image_path, const char *dir)
{
    Image image;
    char partial[MAX_PATH], text[300];
    uint32_t root[2];
    uint8_t *table;
    uint64_t room;
    int ok;
    if (!image_open(&image, image_path)) {
        snprintf(text, sizeof text, "%s is not an Xbox disc image.", image_path);
        MessageBoxA(NULL, text, "Serious Sam", MB_ICONWARNING);
        return 0;
    }
    if (!image_read(&image, 32ull * SECTOR + 20, root, sizeof root) || !(table = read_table(&image, root[0], root[1]))) {
        fclose(image.file);
        return 0;
    }
    ok = walk(&image, table, root[1], 0, 0, NULL);
    partial[0] = 0;
    if (ok && (room = free_space(s_exe_dir)) < image.total + (64ull << 20)) {
        snprintf(text, sizeof text, "Extracting the disc needs %.1f GB free beside the program; there is %.1f GB.",
                 image.total / 1e9, room / 1e9);
        MessageBoxA(NULL, text, "Serious Sam", MB_ICONWARNING);
        ok = 0;
    }
    if (ok) ok = make_partial(partial);
    if (ok) {
        progress_open(&image);
        snprintf(text, sizeof text, "Extracting the game's files from your disc image, once (%.1f GB)...\n%s",
                 image.total / 1e9, image_path);
        progress_show(&image, text);
        ok = walk(&image, table, root[1], 0, 0, partial);
        progress_close(&image);
    }
    free(table);
    fclose(image.file);
    if (ok) ok = MoveFileA(partial, dir) != 0;
    if (!ok) {
        snprintf(text, sizeof text, "The game's files could not be extracted from\n%s", image_path);
        MessageBoxA(NULL, text, "Serious Sam", MB_ICONERROR);
    }
    fprintf(stderr, "[GAME] %s %s into %s\n", ok ? "extracted" : "could not extract", image_path, dir);
    return ok;
}

/* A disc image beside the program, if there is one. */
static int image_beside(char *path, size_t size)
{
    WIN32_FIND_DATAA found;
    char pattern[MAX_PATH];
    HANDLE search;
    int got = 0;
    snprintf(pattern, sizeof pattern, "%s" HOST_SEPARATOR "*", s_exe_dir);
    search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) return 0;
    do {
        const char *dot = strrchr(found.cFileName, '.');
        if (!dot || found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY || (_stricmp(dot, ".iso") && _stricmp(dot, ".xiso"))) continue;
        snprintf(path, size, "%s" HOST_SEPARATOR "%s", s_exe_dir, found.cFileName);
        got = 1;
    } while (!got && FindNextFileA(search, &found));
    FindClose(search);
    return got;
}

/* The player's choice: a disc image or an extracted default.xbe. */
static int ask(char *path, size_t size)
{
#ifndef _WIN32
    (void)path; (void)size;
    MessageBoxA(NULL, "Serious Sam needs your copy of the game (original Xbox, USA). Put its disc image (.iso or .xiso) "
                "beside this program, which extracts it once, or start it with the folder of the extracted files: "
                "./serious_sam_recomp <folder>", "Serious Sam", MB_ICONINFORMATION);
    return 0;
#else
    OPENFILENAMEA dialog;
    if (MessageBoxA(NULL, "Serious Sam needs your copy of the game (original Xbox, USA).\n\n"
                    "Choose its disc image (.iso or .xiso), which is extracted once beside this program, "
                    "or the default.xbe in a folder of its extracted files.",
                    "Serious Sam", MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
        return 0;
    memset(&dialog, 0, sizeof dialog);
    path[0] = 0;
    dialog.lStructSize = sizeof dialog;
    dialog.lpstrFilter = "Serious Sam (disc image or default.xbe)\0*.iso;*.xiso;default.xbe\0All files\0*.*\0";
    dialog.lpstrFile = path;
    dialog.nMaxFile = (DWORD)size;
    dialog.lpstrTitle = "Your copy of Serious Sam";
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    return GetOpenFileNameA(&dialog) != 0;
#endif
}

int game_files_locate(const char *build_dir, char *dir, size_t size)
{
    char candidate[MAX_PATH], chosen[MAX_PATH], *slash;
    const char *env = getenv("RECOMP_GAME_DIR");

    GetModuleFileNameA(NULL, s_exe_dir, sizeof s_exe_dir);
    if ((slash = strrchr(s_exe_dir, HOST_SEPARATOR_CHAR)) != NULL) *slash = 0;
    snprintf(s_ini_path, sizeof s_ini_path, "%s" HOST_SEPARATOR "serious_sam_settings.ini", s_exe_dir);

    /* RECOMP_GAME_SETUP=1: as a new install, only what is beside the program. */
    int fresh = getenv("RECOMP_GAME_SETUP") && atoi(getenv("RECOMP_GAME_SETUP")) != 0;

    if (env && *env) {
        if (!usable_dir(env, 1)) {
            fprintf(stderr, "[GAME] RECOMP_GAME_DIR does not contain the supported USA game files\n");
            return 0;
        }
        snprintf(dir, size, "%s", env);
        return 1;
    }
    GetPrivateProfileStringA("paths", "game_dir", "", candidate, sizeof candidate, s_ini_path);
    if (!fresh && *candidate && usable_dir(candidate, 0)) { snprintf(dir, size, "%s", candidate); return 1; }
    snprintf(candidate, sizeof candidate, "%s" HOST_SEPARATOR "game", s_exe_dir);
    if (usable_dir(candidate, 1)) { snprintf(dir, size, "%s", candidate); return 1; }
    {
        int beside = image_beside(chosen, sizeof chosen);
        if (!beside && !fresh && build_dir && usable_dir(build_dir, 0)) {
            WritePrivateProfileStringA("paths", "game_dir", build_dir, s_ini_path);
            snprintf(dir, size, "%s", build_dir);
            return 1;
        }
        if (!beside && !ask(chosen, sizeof chosen))
            return 0;
    }
    {
        for (;;) {
            size_t n = strlen(chosen);
            if (n > 12 && !_stricmp(chosen + n - 12, HOST_SEPARATOR "default.xbe")) {
                chosen[n - 12] = 0;                 /* its folder */
                if (usable_dir(chosen, 1)) break;
            } else if (extract_image(chosen, candidate)) {
                if (usable_dir(candidate, 1)) {
                    snprintf(chosen, sizeof chosen, "%s", candidate);
                    break;
                }
                /* Keep extracted files on a version mismatch; never delete a player folder. */
            }
            if (!ask(chosen, sizeof chosen)) return 0;
        }
        WritePrivateProfileStringA("paths", "game_dir", chosen, s_ini_path);
        snprintf(dir, size, "%s", chosen);
        return 1;
    }
    return 0;
}
