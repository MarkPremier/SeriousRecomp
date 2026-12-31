#ifndef GRO_FILES_H
#define GRO_FILES_H

#include <stddef.h>
#include <stdint.h>

/* The game's archives (.gro), read only: they are zip files. */
typedef struct GroFile GroFile;

GroFile *gro_open(const char *path);            /* NULL: not there, or not one */
void gro_close(GroFile *gro);
/* A file of it into memory the caller frees; 0 if it is not there or damaged.
 * Upper and lower case, / and \ are the same in a name. (`gro`: a GroFile.) */
int gro_read(void *gro, const char *name, uint8_t **data, size_t *size);

#endif
