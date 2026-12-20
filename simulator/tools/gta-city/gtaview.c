/*
 * GTA 1's city as the game draws it, for comparison with the clock's lines (flyover.js side): the map's
 * blocks with the textures of the 8-bit style file (.GRY), seen by the same camera as gtacity.c.
 *   gtaview MAP.CMP STYLE.GRY WIDTH HEIGHT PIXELS_PER_UNIT
 * then on stdin one view a line ("x y height scale angle", as gtacity_host), out a picture each
 * (WIDTH x HEIGHT, RGB). For the Mac only: not part of what goes into DOSBox.
 *
 * The style file (version 325): 13 u32 sizes (side, lid and aux textures, animations, palette, remap, remap
 * index, objects, cars, sprite info, sprite graphics, sprite numbers), then the data in that order. The
 * textures are 64 x 64 bytes, four to a row of 256, all three kinds one atlas; the palette 256 x RGB, 6 bits
 * each. A block's texture number n is tile n of its kind (0: none).
 *
 * The picture: every block's lid and the sides that face the camera, texture-mapped (a homography per face),
 * with a depth buffer by height: from straight above, what is higher is nearer. A block in level z spans
 * 3 - z to 4 - z blocks above the street; a sloped one's lid follows its slope (gtacity.c's surface()).
 * Flat blocks (fences, lamps) are see-through where their texture is 0. Not drawn: cars, people, the
 * animations, the game's own lighting (the sides are a little darker instead).
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N 256

static uint8_t cmp[1 << 20], gry[4 << 20];
static const uint8_t *col, *blk, *side_t;
static uint32_t col_size, blk_size;
static int n_side, n_lid;
static uint8_t pal[256][3];
static int W, H;
static float P;
static uint8_t *rgb;
static float *depth;

static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* ---------------------------------------------------------------- the camera (gtacity.c's projection) */

static float vx, vy, vh, vscale, ca, sa;

static void project(float x, float y, float h, float *px, float *py)
{
    float k = vscale * vh / fmaxf(vh - h, 0.5f), dx = x - vx, dy = y - vy;
    float u = (dx * ca + dy * sa) * k, v = (dx * sa - dy * ca) * k;

    *px = (float)W / 2.0f + u * P;
    *py = (float)H / 2.0f - v * P;
}

/* ---------------------------------------------------------------- a face */

/* The homography from the unit square (s, t) to the screen quad p[4] (corners at 00, 10, 11, 01), inverted */
static int square_to_quad(const float p[4][2], float m[9])
{
    float x0 = p[0][0], y0 = p[0][1], x1 = p[1][0], y1 = p[1][1], x2 = p[2][0], y2 = p[2][1], x3 = p[3][0], y3 = p[3][1];
    float dx1 = x1 - x2, dx2 = x3 - x2, dy1 = y1 - y2, dy2 = y3 - y2, sx = x0 - x1 + x2 - x3, sy = y0 - y1 + y2 - y3;
    float g, h, den = dx1 * dy2 - dx2 * dy1;

    if (fabsf(den) < 1e-9f) {
        return 0;
    }
    g = (sx * dy2 - sy * dx2) / den;
    h = (dx1 * sy - dy1 * sx) / den;
    m[0] = x1 - x0 + g * x1; m[1] = x3 - x0 + h * x3; m[2] = x0;
    m[3] = y1 - y0 + g * y1; m[4] = y3 - y0 + h * y3; m[5] = y0;
    m[6] = g; m[7] = h; m[8] = 1.0f;
    return 1;
}

static int invert(const float a[9], float b[9])
{
    float d = a[0] * (a[4] * a[8] - a[5] * a[7]) - a[1] * (a[3] * a[8] - a[5] * a[6]) + a[2] * (a[3] * a[7] - a[4] * a[6]);

    if (fabsf(d) < 1e-12f) {
        return 0;
    }
    b[0] = (a[4] * a[8] - a[5] * a[7]) / d; b[1] = (a[2] * a[7] - a[1] * a[8]) / d; b[2] = (a[1] * a[5] - a[2] * a[4]) / d;
    b[3] = (a[5] * a[6] - a[3] * a[8]) / d; b[4] = (a[0] * a[8] - a[2] * a[6]) / d; b[5] = (a[2] * a[3] - a[0] * a[5]) / d;
    b[6] = (a[3] * a[7] - a[4] * a[6]) / d; b[7] = (a[1] * a[6] - a[0] * a[7]) / d; b[8] = (a[0] * a[4] - a[1] * a[3]) / d;
    return 1;
}

/* A face: its corners in the map (x, y, h at 00, 10, 11, 01 of its texture), the tile, its turn (0 to 3,
   quarter turns) and flip, see-through where 0, light (1: as the texture) */
static void face(const float c[4][3], const uint8_t *tile, int turn, int flip, int clear, float light)
{
    float q[4][2], m[9], inv[9], lo_x = 1e9f, hi_x = -1e9f, lo_y = 1e9f, hi_y = -1e9f;
    int i, x, y, x0, x1, y0, y1;

    for (i = 0; i < 4; i++) {
        if (c[i][2] >= vh - 0.5f) {
            return;
        }
        project(c[i][0], c[i][1], c[i][2], &q[i][0], &q[i][1]);
        lo_x = fminf(lo_x, q[i][0]); hi_x = fmaxf(hi_x, q[i][0]);
        lo_y = fminf(lo_y, q[i][1]); hi_y = fmaxf(hi_y, q[i][1]);
    }
    if (hi_x < 0 || hi_y < 0 || lo_x >= (float)W || lo_y >= (float)H || !square_to_quad(q, m) || !invert(m, inv)) {
        return;
    }
    x0 = lo_x < 0 ? 0 : (int)lo_x;
    y0 = lo_y < 0 ? 0 : (int)lo_y;
    x1 = hi_x >= (float)W ? W - 1 : (int)hi_x;
    y1 = hi_y >= (float)H ? H - 1 : (int)hi_y;
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            float px = (float)x + 0.5f, py = (float)y + 0.5f, w = inv[6] * px + inv[7] * py + inv[8];
            float s = (inv[0] * px + inv[1] * py + inv[2]) / w, t = (inv[3] * px + inv[4] * py + inv[5]) / w, h, u, v, k;
            int tu, tv, ci;
            uint8_t *o;

            if (s < 0.0f || s >= 1.0f || t < 0.0f || t >= 1.0f) {
                continue;
            }
            h = c[0][2] * (1 - s) * (1 - t) + c[1][2] * s * (1 - t) + c[2][2] * s * t + c[3][2] * (1 - s) * t;
            if (h < depth[y * W + x] - 1e-4f) {
                continue;
            }
            u = flip ? 1.0f - s : s;
            v = t;
            for (i = 0; i < turn; i++) {        /* a quarter turn, clockwise */
                k = u;
                u = v;
                v = 1.0f - k;
            }
            tu = (int)(u * 64.0f) & 63;
            tv = (int)(v * 64.0f) & 63;
            ci = tile[tv * 256 + tu];
            if (clear && ci == 0) {
                continue;
            }
            depth[y * W + x] = h;
            o = rgb + 3 * (y * W + x);
            for (i = 0; i < 3; i++) {
                o[i] = (uint8_t)fminf(255.0f, (float)pal[ci][i] * 255.0f / 63.0f * light);
            }
        }
    }
}

/* Side, lid and aux textures are one atlas, four tiles to a row from the side textures' start (the
   sections end in the middle of a row): lid n is tile n_side + n */
static const uint8_t *tile_of(int first, int count, int n)
{
    if (n <= 0 || n >= count) {
        return NULL;
    }
    n += first;
    return side_t + (n / 4) * 64 * 256 + (n % 4) * 64;
}

/* ---------------------------------------------------------------- the blocks */

/* A sloped lid's height at a corner, above its block's floor (gtacity.c's surface()) */
static float slope_at(int s, int cx, int cy)
{
    int len, q, j, t;

    if (s >= 1 && s <= 8) { len = 2; q = (s - 1) / 2; j = (s - 1) % 2; }
    else if (s >= 9 && s <= 40) { len = 8; q = (s - 9) / 8; j = (s - 9) % 8; }
    else if (s >= 41 && s <= 44) { len = 1; q = s - 41; j = 0; }
    else return 1.0f;
    t = q == 0 ? 1 - cy : q == 1 ? cy : q == 2 ? 1 - cx : cx;
    return (float)(j + t) / (float)len;
}

static void block(int x, int y, int z, unsigned b)
{
    const uint8_t *p = blk + 8 * b, *t;
    unsigned type = u16(p), ext = p[2];
    int s = type >> 8 & 63, flat = type >> 7 & 1;
    float fx = (float)x, fy = (float)y, lo = (float)(3 - z), hi = (float)(4 - z);

    /* the sides that face the camera: left (-x), right (+x), top (-y), bottom (+y); the texture's top up */
    if ((t = tile_of(0, n_side, p[3])) && vx < fx) {
        float c[4][3] = { { fx, fy, hi }, { fx, fy + 1, hi }, { fx, fy + 1, lo }, { fx, fy, lo } };
        face(c, t, 0, ext >> 6 & 1, flat, 0.8f);
    }
    if ((t = tile_of(0, n_side, p[4])) && vx > fx + 1) {
        float c[4][3] = { { fx + 1, fy + 1, hi }, { fx + 1, fy, hi }, { fx + 1, fy, lo }, { fx + 1, fy + 1, lo } };
        face(c, t, 0, ext >> 6 & 1, flat, 0.8f);
    }
    if ((t = tile_of(0, n_side, p[5])) && vy < fy) {
        float c[4][3] = { { fx + 1, fy, hi }, { fx, fy, hi }, { fx, fy, lo }, { fx + 1, fy, lo } };
        face(c, t, 0, ext >> 5 & 1, flat, 0.65f);
    }
    if ((t = tile_of(0, n_side, p[6])) && vy > fy + 1) {
        float c[4][3] = { { fx, fy + 1, hi }, { fx + 1, fy + 1, hi }, { fx + 1, fy + 1, lo }, { fx, fy + 1, lo } };
        face(c, t, 0, ext >> 5 & 1, flat, 0.65f);
    }
    if ((t = tile_of(n_side, n_lid, p[7]))) {
        float c[4][3] = { { fx, fy, lo + slope_at(s, 0, 0) }, { fx + 1, fy, lo + slope_at(s, 1, 0) },
                          { fx + 1, fy + 1, lo + slope_at(s, 1, 1) }, { fx, fy + 1, lo + slope_at(s, 0, 1) } };
        face(c, t, type >> 14 & 3, 0, flat, 1.0f);
    }
}

static void render(void)
{
    float reach = hypotf((float)W, (float)H) / 2.0f / P / vscale + 2.0f;
    int r = (int)ceilf(reach), x, y, i, z;

    memset(rgb, 0, (size_t)(3 * W * H));
    for (i = 0; i < W * H; i++) {
        depth[i] = -10.0f;
    }
    /* level by level from the bottom, and in each from far to near: the depth buffer sorts the rest */
    for (z = 5; z >= 0; z--) {
        for (y = (int)vy - r; y <= (int)vy + r; y++) {
            for (x = (int)vx - r; x <= (int)vx + r; x++) {
                uint32_t at;
                int top;

                if (x < 0 || y < 0 || x >= N || y >= N) {
                    continue;
                }
                at = u32(cmp + 28 + 4 * (y * N + x));
                top = u16(col + at);
                if (z >= top) {
                    block(x, y, z, u16(col + at + 2 + 2 * (z - top)));
                }
            }
        }
    }
}

int main(int argc, char **argv)
{
    FILE *f;
    size_t nc, ng;
    uint32_t sz[13];
    int i;

    if (argc != 6) {
        fprintf(stderr, "usage: gtaview MAP.CMP STYLE.GRY WIDTH HEIGHT PIXELS_PER_UNIT\n");
        return 2;
    }
    if (!(f = fopen(argv[1], "rb"))) { perror(argv[1]); return 1; }
    nc = fread(cmp, 1, sizeof cmp, f);
    fclose(f);
    if (!(f = fopen(argv[2], "rb"))) { perror(argv[2]); return 1; }
    ng = fread(gry, 1, sizeof gry, f);
    fclose(f);
    if (nc < 28 + 4 * N * N || u32(cmp) != 331 || ng < 52 || u32(gry) != 325) {
        fprintf(stderr, "not a GTA 1 map and 8-bit style\n");
        return 1;
    }
    col_size = u32(cmp + 16);
    blk_size = u32(cmp + 20);
    col = cmp + 28 + 4 * N * N;
    blk = col + col_size;
    for (i = 0; i < 13; i++) {
        sz[i] = u32(gry + 4 * i);
    }
    side_t = gry + 52;
    n_side = (int)(sz[1] / 4096);
    n_lid = (int)(sz[2] / 4096);
    memcpy(pal, gry + 52 + sz[1] + sz[2] + sz[3] + sz[4], 768);
    W = atoi(argv[3]);
    H = atoi(argv[4]);
    P = (float)atof(argv[5]);
    rgb = malloc((size_t)(3 * W * H));
    depth = malloc(sizeof *depth * (size_t)(W * H));
    while (scanf("%f %f %f %f %f", &vx, &vy, &vh, &vscale, &ca) == 5) {
        float a = ca;

        ca = cosf(a);
        sa = sinf(a);
        render();
        fwrite(rgb, 1, (size_t)(3 * W * H), stdout);
    }
    (void)blk_size;
    return 0;
}
