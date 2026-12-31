/* What a new player's game compiles while it starts.
 *
 * The renderer keeps a list of the shaders a machine has used and makes them
 * at the next start, so nothing is late -- from the second run on. In the
 * first, everything new waited for its own compile. This is such a list to
 * begin with, of the pixel shaders the menus and levels were seen to use.
 * They are the renderer's settings; the game's own vertex programs are not
 * among them. RECOMP_SHADER_SEED=0 is without it. */
#include <stdint.h>

extern void nv2a_gpu_set_shader_seed(const uint32_t *pixel_shaders, uint32_t words);

static const uint32_t k_seed[] = {
#include "shader_seed.inc"
};

void shader_seed_start(void)
{
    nv2a_gpu_set_shader_seed(k_seed, sizeof k_seed / sizeof *k_seed);
}
