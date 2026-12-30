#ifndef TEXTURE_FOLDER_H
#define TEXTURE_FOLDER_H

enum { TEXTURES_ORIGINAL, TEXTURES_CUSTOM, TEXTURES_EXPORT };

/* The game's pictures as they are, the player's from <folder>/textures in
 * their place, or each written to <folder>/texture_export as it is drawn. */
void texture_folder_use(const char *folder, int mode);

#endif
