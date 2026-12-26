/* Two copper sheets with FR4 between them, losing heat to the air: for heat.py. SOR on a grid.
 * In: int nx ny nvia; float unused, kt (copper, W/K per square), ks (FR4 in its plane, half the board), kv (through, W/K per node), hc (air, W/K per
 * node), kvia; int net[2][ny][nx] (0 none); float p[2][ny][nx] (W); nvia x int node. Out: float t[2][ny][nx], K above the air. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static void rd(void *p, size_t n) { if (fread(p, 1, n, stdin) != n) exit(1); }
int main(void)
{
    int hd[3]; float c[6];
    rd(hd, sizeof hd); rd(c, sizeof c);
    int nx = hd[0], ny = hd[1], n = nx * ny;
    int *net = malloc(8 * n); rd(net, 8 * n);
    float *p = malloc(8 * n); rd(p, 8 * n);
    int *via = malloc(4 * hd[2] + 4); rd(via, 4 * hd[2]);
    float *gz = malloc(4 * n);
    for (int i = 0; i < n; i++) gz[i] = c[3];
    for (int i = 0; i < hd[2]; i++) gz[via[i]] += c[5];
    double *t = calloc(2 * n, sizeof *t);
    float *gx = calloc(2 * n, 4), *gy = calloc(2 * n, 4);
    for (int l = 0; l < 2; l++) for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
        int q = l * n + j * nx + i;
        if (i < nx - 1) gx[q] = c[2] + (net[q] && net[q] == net[q + 1] ? c[1] : 0);
        if (j < ny - 1) gy[q] = c[2] + (net[q] && net[q] == net[q + nx] ? c[1] : 0);
    }
    int it;
    double mx = 1;
    for (it = 0; it < 60000 && mx > 1e-7; it++) {
        mx = 0;
        for (int l = 0; l < 2; l++) for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
            int q = l * n + j * nx + i;
            double g = c[4], s = p[q];
#define E(w, o) { double ww = w; g += ww; s += ww * t[o]; }
            if (i) E(gx[q - 1], q - 1)
            if (i < nx - 1) E(gx[q], q + 1)
            if (j) E(gy[q - nx], q - nx)
            if (j < ny - 1) E(gy[q], q + nx)
            E(gz[j * nx + i], (1 - l) * n + j * nx + i)
            double d = 1.95 * (s / g - t[q]);
            t[q] += d;
            if (fabs(d) > mx) mx = fabs(d);
        }
    }
    fprintf(stderr, "%d sweeps, last change %.1e K\n", it, mx);
    for (int i = 0; i < 2 * n; i++) { float f = t[i]; fwrite(&f, 4, 1, stdout); }
    return 0;
}
