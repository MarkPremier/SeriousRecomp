#ifndef WEAPON_WHEEL_H
#define WEAPON_WHEEL_H

#include <stddef.h>
#include <stdint.h>

/* The weapon wheel's picture: what is chosen for a stick direction, and the
 * triangles that show it. No guest memory, no renderer: pc_wheel.c says which
 * weapons and when, the toolkit's overlay (nv2a_gpu_overlay) draws. */

#define WHEEL_MAX 15
#define WHEEL_FLOATS 8                  /* a vertex: x, y, u, v, red, green, blue, alpha */
#define WHEEL_VERTICES 24576            /* more than a full wheel takes */
#define WHEEL_FONT_WIDTH 512            /* the font's texture, the atlas' top left */
#define WHEEL_FONT_HEIGHT 512
#define WHEEL_LINES 512                 /* the scan lines' image, beside it: the wheel's square, a picture's height wide */
#define WHEEL_LINES_LEFT 512
#define WHEEL_PICTURE_WIDTH 256
#define WHEEL_PICTURE_HEIGHT 192
#define WHEEL_ATLAS_WIDTH (4 * WHEEL_PICTURE_WIDTH)
#define WHEEL_ATLAS_HEIGHT (WHEEL_FONT_HEIGHT + 8 * WHEEL_PICTURE_HEIGHT)   /* 15 pictures, and 15 pale */

typedef struct WheelWeapon {
    int id;                             /* the game's number for it, 1 to 15 */
    int usable;                         /* it can be switched to: owned, with ammunition */
    char ammo[24];                      /* its count as shown; empty: takes none */
} WheelWeapon;

/* The game's font: `atlas` (WHEEL_ATLAS_WIDTH x _HEIGHT, BGRA) with the font's
 * texture in its top left (a corner is made white here, for the plain shapes)
 * and the .fnt file. 0 if the file is not as expected. */
int weapon_wheel_font(uint32_t *atlas, const uint8_t *fnt, size_t size);

/* A file of the game's archive into memory the caller frees; 0 if there is none. */
typedef int (*WheelRead)(void *context, const char *path, uint8_t **data, size_t *size);

/* All of the atlas from the game's files (weapon_pictures.c): the font, and
 * the weapons' models drawn. 0: no font, so no wheel. `drawn`: a bit for each
 * weapon that has a picture. */
int weapon_wheel_load(uint32_t *atlas, WheelRead read, void *context, uint32_t *drawn);

/* Which weapons the wheel shows by their picture in `atlas`; the others are
 * shown by name. */
void weapon_wheel_use_pictures(const uint32_t *atlas, uint32_t ids);

/* Where in the atlas a weapon's picture is: in colour, or pale, for one without
 * ammunition. */
void weapon_wheel_picture_place(int id, int pale, int *left, int *top);

/* The place a stick at (x right, y up; -1 to 1) points to among `count`, the
 * first at the top and the others clockwise. A stick near rest keeps
 * `previous` (-1: none yet), and so does one barely over its edge. */
int weapon_wheel_pick(int count, int previous, float x, float y);

/* The wheel's vertices, at most WHEEL_VERTICES, into `out`; how many. `chosen`
 * and `in_hand` are places in `weapons` or -1; `shown` fades it in, 0 to 1,
 * and `lifted` moves the chosen one out of the ring. The frame behind it is
 * the overlay's to blur. Positions are from the picture's middle, right and
 * down, in its heights. */
int weapon_wheel_build(const WheelWeapon *weapons, int count, int chosen, int in_hand, float shown, float lifted,
                       float *out);

#endif
