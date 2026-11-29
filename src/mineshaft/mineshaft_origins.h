#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Fill out_x/out_z with block origins (chunk*16). Returns count written (<= max_out). */
int dungeon_get_mineshaft_origins(int mc, uint64_t seed, int cx0, int cz0, int cx1, int cz1,
                                  int *out_x, int *out_z, int max_out);

#ifdef __cplusplus
}
#endif
