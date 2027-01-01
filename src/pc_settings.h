#ifndef SAM_PC_SETTINGS_H
#define SAM_PC_SETTINGS_H
#include <stddef.h>
enum { PC_RESOLUTION, PC_ASPECT, PC_DISPLAY, PC_VSYNC, PC_FRAMES, PC_AF, PC_AA, PC_OCCLUSION, PC_TEXTURES, PC_FOV, PC_WEAPON_FOV, PC_CROSSHAIR, PC_CROSSHAIR_SIZE, PC_QUICK_SAVE, PC_WEAPON_WHEEL, PC_RENDERER, PC_VIDEO_DEFAULTS,
       PC_SETTINGS_ROWS };
void pc_settings_load(const char *controls_ini);
/* The chosen picture shape in a level, width over height (4:3 at least). */
float pc_settings_aspect(void);
/* Whether F5 and F9 save and load. */
int pc_settings_quick_save(void);
int pc_settings_weapon_wheel(void);
const char *pc_settings_label(int row);
void pc_settings_value(int row, char *out, size_t size);
void pc_settings_step(int row, int direction);
void pc_settings_poll(void);
#endif
