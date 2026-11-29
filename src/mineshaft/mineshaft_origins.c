#include "mineshaft_origins.h"

#include "finders.h"

#include <stdlib.h>

int dungeon_get_mineshaft_origins(int mc, uint64_t seed, int cx0, int cz0, int cx1, int cz1,
                                  int *out_x, int *out_z, int max_out)
{
    if (max_out <= 0 || !out_x || !out_z)
        return 0;
    Pos *buf = (Pos *)malloc(sizeof(Pos) * (size_t)max_out);
    if (!buf)
        return 0;
    int n = getMineshafts(mc, seed, cx0, cz0, cx1, cz1, buf, max_out);
    if (n > max_out)
        n = max_out;
    for (int i = 0; i < n; i++) {
        out_x[i] = buf[i].x;
        out_z[i] = buf[i].z;
    }
    free(buf);
    return n;
}
