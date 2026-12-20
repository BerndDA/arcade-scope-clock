/*
 * gtacity.c on the Mac, for still.js: gtacity_host MAP.CMP [STYLE.GRY], then on stdin one view a line
 * ("x y height scale angle flags t", then perhaps things, 10 numbers each: x 4, y 4, h, kind, as gtacity_things()
 * takes them; they come first), out for each the number of shapes (int32), how many there were before any were left out (int32), and the shapes (20 bytes each,
 * as shapes_host.c gives VICE's).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gtacity.h"

int main(int argc, char **argv)
{
    static gtacity_map_t map;
    static gtacity_shape_t s[GTACITY_MAX];
    static uint8_t cmp[1 << 20];
    static gtacity_thing_t things[512];
    static char line[1 << 16];
    gtacity_view_t v;
    FILE *f;
    size_t len;
    int flags;

    if (argc < 2 || argc > 3 || (f = fopen(argv[1], "rb")) == NULL) {
        fprintf(stderr, "usage: gtacity_host MAP.CMP [STYLE.GRY]\n");
        return 2;
    }
    len = fread(cmp, 1, sizeof cmp, f);
    fclose(f);
    if (gtacity_load(&map, cmp, len) != 0) {
        fprintf(stderr, "%s: not a GTA 1 map\n", argv[1]);
        return 1;
    }
    if (argc == 3) {                            /* the road markings */
        static uint8_t gry[4 << 20];

        if ((f = fopen(argv[2], "rb")) == NULL) {
            perror(argv[2]);
            return 1;
        }
        len = fread(gry, 1, sizeof gry, f);
        fclose(f);
        if (gtacity_style(&map, gry, len) != 0) {
            fprintf(stderr, "%s: not an 8-bit GTA 1 style\n", argv[2]);
            return 1;
        }
    }
    while (fgets(line, sizeof line, stdin) != NULL) {
        char *p = line, *end;
        int32_t n = 0, w, nt = 0, k;
        float num[10];

        if (sscanf(p, "%f %f %f %f %f %d %f", &v.x, &v.y, &v.height, &v.scale, &v.angle, &flags, &v.t) != 7)
            break;
        for (k = 0; k < 7; k++)
            strtof(p, &end), p = end;
        for (;;) {
            for (k = 0; k < 10; k++) {
                num[k] = strtof(p, &end);
                if (end == p)
                    break;
                p = end;
            }
            if (k < 10 || nt == (int)(sizeof things / sizeof things[0]))
                break;
            for (k = 0; k < 4; k++) {
                things[nt].x[k] = num[k];
                things[nt].y[k] = num[4 + k];
            }
            things[nt].h = num[8];
            things[nt].kind = (uint8_t)num[9];
            nt++;
        }
        n = gtacity_things(&v, things, nt, s, GTACITY_MAX);
        n += gtacity_shapes(&map, &v, flags, s + n, GTACITY_MAX - n);
        w = gtacity_wanted();
        fwrite(&n, sizeof n, 1, stdout);
        fwrite(&w, sizeof w, 1, stdout);
        fwrite(s, sizeof s[0], (size_t)n, stdout);
    }
    return 0;
}
