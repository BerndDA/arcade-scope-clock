/*
 * gtacity.c on the Mac, for still.js: gtacity_host MAP.CMP, then on stdin one view a line
 * ("x y height scale angle flags"), out for each the number of shapes (int32) and the shapes (20 bytes each,
 * as shapes_host.c gives VICE's).
 */
#include <stdio.h>
#include <stdlib.h>

#include "gtacity.h"

int main(int argc, char **argv)
{
    static gtacity_map_t map;
    static gtacity_shape_t s[GTACITY_MAX];
    static uint8_t cmp[1 << 20];
    gtacity_view_t v;
    FILE *f;
    size_t len;
    int flags;

    if (argc != 2 || (f = fopen(argv[1], "rb")) == NULL) {
        fprintf(stderr, "usage: gtacity_host MAP.CMP\n");
        return 2;
    }
    len = fread(cmp, 1, sizeof cmp, f);
    fclose(f);
    if (gtacity_load(&map, cmp, len) != 0) {
        fprintf(stderr, "%s: not a GTA 1 map\n", argv[1]);
        return 1;
    }
    while (scanf("%f %f %f %f %f %d", &v.x, &v.y, &v.height, &v.scale, &v.angle, &flags) == 6) {
        int32_t n = gtacity_shapes(&map, &v, flags, s, GTACITY_MAX);

        fwrite(&n, sizeof n, 1, stdout);
        fwrite(s, sizeof s[0], (size_t)n, stdout);
    }
    return 0;
}
