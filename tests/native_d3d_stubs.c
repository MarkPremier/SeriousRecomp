/* recomp_manual.c without native_d3d.c: the library's own code, with a chip
 * behind it, which is what these tests are about. */
#include <stdint.h>
#include <stdlib.h>

int native_d3d_block(uint32_t time) { (void)time; return 0; }
int native_d3d_kick(void) { return 0; }
int native_d3d_without_chip(void) { return 0; }
void sub_003096D0_gen(void) { abort(); }
