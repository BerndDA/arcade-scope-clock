/* 3D electrostatics for stray.py: finite volumes on a grid, red-black SOR, one thread per net.
 *
 * In (stdin, binary): int nx ny nz nnet ndir nbox; float h; float z[nz]; float eps0layer[nz-1] (relative, each layer);
 * nbox x {int x0 x1 y0 y1 k0 k1; float eps} (cells); ndir x {int node; int netA; float wA; int netB; float wB} (netB -1: none;
 * net 0 is everything held still). Out: the Maxwell matrix in pF, nnet x nnet (net 0 left out), and the last change per net.
 */
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int node, a; float wa; int b; float wb; } dir_t;
typedef struct { int x0, x1, y0, y1, k0, k1; float eps; } box_t;
static int nx, ny, nz, nnet, ndir, nbox;
static float h, *z, *lay, *gx, *gy, *gz;      /* conductances of the edges to +x, +y, +z */
static dir_t *dir;
static double *C, *last;
static unsigned char *fix;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static int next_net = 1;
#define N(i, j, k) ((size_t)(k) * ny * nx + (size_t)(j) * nx + (i))

static void rd(void *p, size_t n) { if (fread(p, 1, n, stdin) != n) { fprintf(stderr, "short input\n"); exit(1); } }

static void solve(int net)
{
    size_t n = (size_t)nx * ny * nz, sx = 1, sy = nx, sz = (size_t)nx * ny;
    float *v = calloc(n, sizeof *v);
    for (int d = 0; d < ndir; d++)
        v[dir[d].node] = (dir[d].a == net ? dir[d].wa : 0) + (dir[d].b == net ? dir[d].wb : 0);
    const float om = 1.93f;
    double e = 0;
    int it;
    for (it = 0; it < 3000; it++) {
        float mx = 0;
        for (int c = 0; c < 2; c++)
            for (int k = 0; k < nz; k++) for (int j = 0; j < ny; j++) for (int i = (j + k + c) & 1; i < nx; i += 2) {
                size_t p = N(i, j, k);
                if (fix[p]) continue;
                float s = 0, g = 0, w;
                if (i) { w = gx[p - sx]; g += w; s += w * v[p - sx]; }
                if (i < nx - 1) { w = gx[p]; g += w; s += w * v[p + sx]; }
                if (j) { w = gy[p - sy]; g += w; s += w * v[p - sy]; }
                if (j < ny - 1) { w = gy[p]; g += w; s += w * v[p + sy]; }
                if (k) { w = gz[p - sz]; g += w; s += w * v[p - sz]; }
                if (k < nz - 1) { w = gz[p]; g += w; s += w * v[p + sz]; }
                float dv = om * (s / g - v[p]);
                v[p] += dv;
                if (fabsf(dv) > mx) mx = fabsf(dv);
            }
        e = mx;
        if (mx < 2e-6f) break;
    }
    double *row = calloc(nnet + 1, sizeof *row);
    for (int d = 0; d < ndir; d++) {
        size_t p = dir[d].node;
        int i = p % nx, j = p / nx % ny, k = p / sz;
        double q = 0;
        if (i) q += gx[p - sx] * (v[p] - v[p - sx]);
        if (i < nx - 1) q += gx[p] * (v[p] - v[p + sx]);
        if (j) q += gy[p - sy] * (v[p] - v[p - sy]);
        if (j < ny - 1) q += gy[p] * (v[p] - v[p + sy]);
        if (k) q += gz[p - sz] * (v[p] - v[p - sz]);
        if (k < nz - 1) q += gz[p] * (v[p] - v[p + sz]);
        row[dir[d].a] += q * dir[d].wa;
        if (dir[d].b >= 0) row[dir[d].b] += q * dir[d].wb;
    }
    for (int m = 1; m <= nnet; m++) C[(net - 1) * nnet + m - 1] = row[m] * 8.8541878e-3;     /* pF, mm */
    last[net - 1] = e;
    free(row);
    free(v);
}

static void *work(void *u)
{
    (void)u;
    for (;;) {
        pthread_mutex_lock(&mu);
        int n = next_net++;
        pthread_mutex_unlock(&mu);
        if (n > nnet) return 0;
        solve(n);
    }
}

int main(int argc, char **argv)
{
    int hd[6];
    rd(hd, sizeof hd);
    nx = hd[0]; ny = hd[1]; nz = hd[2]; nnet = hd[3]; ndir = hd[4]; nbox = hd[5];
    rd(&h, 4);
    z = malloc(4 * nz); rd(z, 4 * nz);
    lay = malloc(4 * nz); rd(lay, 4 * (nz - 1));
    box_t *box = malloc(sizeof *box * (nbox + 1)); rd(box, sizeof *box * nbox);
    dir = malloc(sizeof *dir * ndir); rd(dir, sizeof *dir * ndir);
    size_t n = (size_t)nx * ny * nz, sz = (size_t)nx * ny;
    float *ec = malloc(4 * n);                       /* permittivity of the cell to +x +y +z of each node */
    for (int k = 0; k < nz - 1; k++) for (size_t p = 0; p < sz; p++) ec[k * sz + p] = lay[k];
    for (int b = 0; b < nbox; b++)
        for (int k = box[b].k0; k < box[b].k1; k++) for (int j = box[b].y0; j < box[b].y1; j++) for (int i = box[b].x0; i < box[b].x1; i++)
            ec[N(i, j, k)] = box[b].eps;
    gx = calloc(n, 4); gy = calloc(n, 4); gz = calloc(n, 4);
    for (int k = 0; k < nz - 1; k++) for (int j = 0; j < ny - 1; j++) for (int i = 0; i < nx - 1; i++) {
        size_t p = N(i, j, k);                       /* each cell gives a quarter of its 12 edges */
        float e = ec[p] / 4, d = z[k + 1] - z[k];
        gx[p] += e * d; gx[p + nx] += e * d; gx[p + sz] += e * d; gx[p + nx + sz] += e * d;
        gy[p] += e * d; gy[p + 1] += e * d; gy[p + sz] += e * d; gy[p + 1 + sz] += e * d;
        float a = e * h * h / d;
        gz[p] += a; gz[p + 1] += a; gz[p + nx] += a; gz[p + nx + 1] += a;
    }
    fix = calloc(n, 1);
    for (int d = 0; d < ndir; d++) fix[dir[d].node] = 1;
    C = calloc((size_t)nnet * nnet, sizeof *C);
    last = calloc(nnet, sizeof *last);
    int nt = argc > 1 ? atoi(argv[1]) : 8;
    pthread_t th[64];
    for (int t = 0; t < nt; t++) pthread_create(&th[t], 0, work, 0);
    for (int t = 0; t < nt; t++) pthread_join(th[t], 0);
    for (int i = 0; i < nnet; i++) { for (int j = 0; j < nnet; j++) printf("%.5f ", C[i * nnet + j]); printf("\n"); }
    for (int i = 0; i < nnet; i++) printf("%.1e ", last[i]);
    printf("\n");
    return 0;
}
