#ifndef SAM_PC_VIEW_H
#define SAM_PC_VIEW_H
#include <stdint.h>
/* The player's view, in place of the game's own where chosen (issue #6).
 * fov: degrees across a 4:3 screen, 90 the game's; weapon: degrees added to
 * each weapon's own; crosshair: CROSSHAIR_...; size: 1 is the game's. */
enum { CROSSHAIR_ORIGINAL, CROSSHAIR_DOT, CROSSHAIR_CROSS, CROSSHAIR_CROSS_DOT, CROSSHAIR_CIRCLE, CROSSHAIR_OFF, CROSSHAIRS };
void pc_view_set(float fov, float weapon, int crosshair, float size);
/* Puts them in the game's variables; from its own thread, each frame. */
void pc_view_frame(void);
/* The view angle to use where the game asks for `fov`: the sniper rifle has
 * its own 90 degrees while it is not zoomed. */
float pc_view_fov(float fov);
/* Whether `picture` is the crosshair, and is not to be drawn. */
int pc_view_hides(uint32_t picture);
/* Keys (1) or the controller's buttons (0): `footers` for the pictures in the
 * menus' footers, `keys` for "Please press START to continue". */
void pc_view_prompts(int keys, int footers);
#endif
