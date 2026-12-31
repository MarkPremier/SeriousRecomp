#ifndef SAM_PC_WHEEL_H
#define SAM_PC_WHEEL_H

/* The weapon wheel (PC Settings, off by default), as Turok Evolution's.
 * pc_wheel.c; its picture is weapon_wheel.c's. Main thread, but for start. */

/* Where the game's files are; its pictures are made (by a thread) when the
 * option is first seen on. */
void pc_wheel_start(const char *game_dir);
/* Every tick and every frame. `key`: the wheel's key is held; `play`: a level
 * is being played, no menu or page over it. */
void pc_wheel_update(int key, int play);
/* What the mouse has moved for the view, instead of xbox_FramebufferMouseDelta:
 * nothing while the wheel has it. */
void pc_wheel_look(int *dx, int *dy);
/* The weapon to ask the game for, by its number; once (any thread). 0: none. */
int pc_wheel_choice(void);

#endif
