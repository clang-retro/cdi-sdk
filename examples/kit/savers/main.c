/*
 * savers - screen savers for the CD-i, with a menu to select one.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * Copyright (c) 2026 clang-retro contributors
 *
 * Our versions of the classic screen saver effects: a star field,
 * polygons with trails, curves with trails, a marquee, pipes and a
 * flower box (a turning cube that changes to a ball and a flower). The menu
 * shows the list. Move up and down with the controller and push button 1
 * to start a saver. Push a button in a saver to go back to the menu.
 *
 * The savers draw into the back buffer directly (gfx_back), with no box
 * list. Each buffer shows on every second frame, so each saver keeps what
 * it drew in each buffer and draws it again in the background colour
 * before it draws the next frame. The 68000 has a 16-bit multiply and no
 * divide that is fast, so the savers use tables and fixed-point values.
 */
#include <cdi.h>

#define BG 1                        /* the background: black (colour 0 is transparent) */
#define C_TEXT 2
#define C_DIM 3
#define C_TITLE 5
#define C_FIRST 16                  /* the colours that the savers change */

/* The state of the random numbers. */
static u32 seed = 2026;

/* Returns a random number from 0 to n - 1. */
static int rnd(int n)
{
    seed = seed * 1103515245u + 12345u;
    return (int)((seed >> 16) % (u32)n);
}

/* Returns the colour of hue h (0 to 191) at full saturation, as 0x00RRGGBB. */
static u32 hue(int h)
{
    h %= 192;
    int s = h / 32, up = (h % 32) * 8, dn = 255 - up;    /* six parts of 32 */
    switch (s) {
    case 0: return 0xFF0000u | (u32)up << 8;
    case 1: return (u32)dn << 16 | 0x00FF00u;
    case 2: return 0x00FF00u | (u32)up;
    case 3: return (u32)dn << 8 | 0x0000FFu;
    case 4: return (u32)up << 16 | 0x0000FFu;
    default: return 0xFF0000u | (u32)dn;
    }
}

/* Draws a line from x0, y0 to x1, y1 into buf in colour c. The two ends
   must be on the screen. */
static void line(u8 *buf, int x0, int y0, int x1, int y1, u8 c)
{
    int dx = x1 - x0, dy = y1 - y0;
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -GFX_W : GFX_W;
    if (dx < 0)
        dx = -dx;
    if (dy < 0)
        dy = -dy;
    u8 *p = buf + y0 * GFX_W + x0;
    if (dx >= dy) {
        int e = dx / 2;
        for (int i = dx; i >= 0; i--) {
            *p = c;
            p += sx;
            e -= dy;
            if (e < 0) {
                e += dx;
                p += sy;
            }
        }
    } else {
        int e = dy / 2;
        for (int i = dy; i >= 0; i--) {
            *p = c;
            p += sy;
            e -= dx;
            if (e < 0) {
                e += dy;
                p += sx;
            }
        }
    }
}

/* Returns 1 if the player pushed a button since the last frame. */
static int pushed(void)
{
    pad_read();
    return (pad_pressed() & (PAD_B1 | PAD_B2 | PAD_B12)) != 0;
}

/* Clears the two buffers to the background and removes the labels. */
static void blank(void)
{
    for (int i = 0; i < 16; i++)
        gfx_label_clear(i);
    gfx_background(0, BG);
    gfx_clear_both(BG);
}

/* ------------------------------------------------------------ star field */

#define NSTARS 160
#define ZFAR 256

struct star { s16 x, y, z; };

/* Projection factors: (64 * 256) / z, for each depth z. */
static u16 proj[ZFAR];

/* Puts star s at a random place far away (or at any depth if any is 1). */
static void star_new(struct star *s, int any)
{
    s->x = (s16)(rnd(8192) - 4096);
    s->y = (s16)(rnd(6144) - 3072);
    s->z = (s16)(any ? 16 + rnd(ZFAR - 16) : ZFAR - 1 - rnd(16));
}

/* Stars that fly to the viewer. Near stars are bright and large. */
static void starfield(void)
{
    static struct star st[NSTARS];
    static s16 old[2][NSTARS][2];   /* the position drawn in each buffer */
    static u8 olds[2][NSTARS];      /* and its size (0: none) */
    for (int z = 1; z < ZFAR; z++)
        proj[z] = (u16)(64 * 256 / z);
    for (int i = 0; i < NSTARS; i++)
        star_new(&st[i], 1);
    static const u32 grey[8] = { 0x303030, 0x505050, 0x707070, 0x909090,
                                 0xB0B0B0, 0xD0D0D0, 0xE8E8E8, 0xFFFFFF };
    gfx_palette(grey, C_FIRST, 8);
    for (int b = 0; b < 2; b++)
        for (int i = 0; i < NSTARS; i++)
            olds[b][i] = 0;
    int b = 0;
    while (!pushed()) {
        u8 *buf = gfx_back();
        for (int i = 0; i < NSTARS; i++) {
            if (olds[b][i]) {
                u8 *p = buf + old[b][i][1] * GFX_W + old[b][i][0];
                p[0] = BG;
                if (olds[b][i] > 1) {
                    p[1] = BG;
                    p[GFX_W] = BG;
                    p[GFX_W + 1] = BG;
                }
                olds[b][i] = 0;
            }
            struct star *s = &st[i];
            s->z -= 3;
            if (s->z < 8) {
                star_new(s, 0);
                continue;
            }
            int sx = GFX_W / 2 + ((s32)s->x * proj[s->z] >> 8) / 64;
            int sy = GFX_H / 2 + ((s32)s->y * proj[s->z] >> 8) / 64;
            if (sx < 0 || sy < 0 || sx >= GFX_W - 1 || sy >= GFX_H - 1) {
                star_new(s, 0);
                continue;
            }
            if (s->z > 224)             /* too far to see */
                continue;
            int bright = 7 - s->z / 32;
            u8 *p = buf + sy * GFX_W + sx;
            u8 c = (u8)(C_FIRST + (bright < 0 ? 0 : bright));
            p[0] = c;
            olds[b][i] = 1;
            if (s->z < 64) {
                p[1] = c;
                p[GFX_W] = c;
                p[GFX_W + 1] = c;
                olds[b][i] = 2;
            }
            old[b][i][0] = (s16)sx;
            old[b][i][1] = (s16)sy;
        }
        gfx_swap();
        b ^= 1;
    }
}

/* ------------------------------------------------- polygons and curves */

#define NPOLY 2                     /* shapes */
#define NVERT 4                     /* corners of each shape */
#define TRAIL 6                     /* copies of each shape in each buffer */

struct vert { s16 x, y, dx, dy; };

/* Moves the corner v one step. It bounces at the edges of the screen. */
static void vert_move(struct vert *v)
{
    v->x += v->dx;
    v->y += v->dy;
    if (v->x < 0) { v->x = 0; v->dx = (s16)(1 + rnd(5)); }
    if (v->x >= GFX_W) { v->x = GFX_W - 1; v->dx = (s16)-(1 + rnd(5)); }
    if (v->y < 0) { v->y = 0; v->dy = (s16)(1 + rnd(4)); }
    if (v->y >= GFX_H) { v->y = GFX_H - 1; v->dy = (s16)-(1 + rnd(4)); }
}

/* Puts the corners of the shapes at random places with random speeds. */
static void verts_new(struct vert v[NPOLY][NVERT])
{
    for (int p = 0; p < NPOLY; p++)
        for (int k = 0; k < NVERT; k++) {
            v[p][k].x = (s16)rnd(GFX_W);
            v[p][k].y = (s16)rnd(GFX_H);
            v[p][k].dx = (s16)(rnd(2) ? 1 + rnd(5) : -1 - rnd(5));
            v[p][k].dy = (s16)(rnd(2) ? 1 + rnd(4) : -1 - rnd(4));
        }
}

/* The weights of the cubic Bezier curve at 16 steps (t = i / 16), times 256. */
static u16 bez[17][4];

/* Calculates the Bezier weights. */
static void bez_init(void)
{
    for (int i = 0; i <= 16; i++) {
        int t = i * 16, u = 256 - t;                    /* t and 1 - t, times 256 */
        bez[i][0] = (u16)((s32)u * u / 256 * u / 256);
        bez[i][1] = (u16)(3 * ((s32)u * u / 256 * t / 256));
        bez[i][2] = (u16)(3 * ((s32)u * t / 256 * t / 256));
        bez[i][3] = (u16)((s32)t * t / 256 * t / 256);
    }
}

/* Draws shape s into buf in colour c: a closed polygon, or (if curve is
   1) a Bezier curve with the 4 corners as control points. */
static void shape(u8 *buf, const s16 s[NVERT][2], u8 c, int curve)
{
    if (!curve) {
        for (int k = 0; k < NVERT; k++) {
            int n = (k + 1) % NVERT;
            line(buf, s[k][0], s[k][1], s[n][0], s[n][1], c);
        }
        return;
    }
    int px = s[0][0], py = s[0][1];
    for (int i = 1; i <= 16; i++) {
        s32 x = 0, y = 0;
        for (int k = 0; k < 4; k++) {
            x += (s32)s[k][0] * bez[i][k];
            y += (s32)s[k][1] * bez[i][k];
        }
        int nx = (int)(x >> 8), ny = (int)(y >> 8);
        if (nx >= GFX_W) nx = GFX_W - 1;
        if (ny >= GFX_H) ny = GFX_H - 1;
        line(buf, px, py, nx, ny, c);
        px = nx;
        py = ny;
    }
}

/* Shapes that move and change colour, with trails: polygons, or Bezier
   curves if curve is 1. */
static void trails(int curve)
{
    static struct vert v[NPOLY][NVERT];
    static s16 hist[2][TRAIL][NPOLY][NVERT][2];         /* what each buffer has */
    static u8 have[2][TRAIL];
    verts_new(v);
    bez_init();
    for (int b = 0; b < 2; b++)
        for (int t = 0; t < TRAIL; t++)
            have[b][t] = 0;
    int b = 0, slot = 0, h = rnd(192);
    while (!pushed()) {
        u8 *buf = gfx_back();
        /* Remove the oldest copy in this buffer, then draw the new one in its place. */
        if (have[b][slot])
            for (int p = 0; p < NPOLY; p++)
                shape(buf, (const s16 (*)[2])hist[b][slot][p], BG, curve);
        for (int p = 0; p < NPOLY; p++) {
            for (int k = 0; k < NVERT; k++) {
                vert_move(&v[p][k]);
                hist[b][slot][p][k][0] = v[p][k].x;
                hist[b][slot][p][k][1] = v[p][k].y;
            }
            shape(buf, (const s16 (*)[2])hist[b][slot][p], (u8)(C_FIRST + p), curve);
        }
        have[b][slot] = 1;
        /* The colours change slowly. */
        h++;
        u32 c[NPOLY] = { hue(h), hue(h + 96) };
        gfx_palette(c, C_FIRST, NPOLY);
        gfx_swap();
        b ^= 1;
        if (!b)
            slot = (slot + 1) % TRAIL;
    }
}

/* ---------------------------------------------------------------- marquee */

/* Text that moves across the screen from right to left, and changes colour. */
static void marquee(void)
{
    static const char *msg = "clang-retro on the Philips CD-i";
    const int scale = 4;
    int w = gfx_text_width(msg, scale);
    int x = GFX_W, y = rnd(GFX_H - 8 * scale), h = 0;
    gfx_background(0, BG);
    while (!pushed()) {
        gfx_restore();
        gfx_text(x, y, msg, C_FIRST, scale);
        u32 c = hue(h);
        gfx_palette(&c, C_FIRST, 1);
        h += 2;
        x -= 8;
        if (x < -w) {
            x = GFX_W;
            y = rnd(GFX_H - 8 * scale);
        }
        gfx_swap();
    }
}

/* ------------------------------------------------------------------ pipes */

#define CELL 12                     /* the size of a grid cell in pixels */
#define GW (GFX_W / CELL)
#define GH (GFX_H / CELL)
#define NPIPE 3

/* Draws a pipe part into buf: a bar of width 6 from cell (x0, y0) to the
   next cell in direction d (0 right, 1 down, 2 left, 3 up), in colour c. */
static void pipe_part(u8 *buf, int x0, int y0, int d, u8 c)
{
    int px = x0 * CELL + CELL / 2 - 3, py = y0 * CELL + CELL / 2 - 3;
    int w = 6, h = 6;
    if (d == 0) w += CELL;
    if (d == 1) h += CELL;
    if (d == 2) { px -= CELL; w += CELL; }
    if (d == 3) { py -= CELL; h += CELL; }
    for (int y = 0; y < h; y++) {
        u8 *p = buf + (py + y) * GFX_W + px;
        /* A light line on the top or left edge makes the pipe look round. */
        for (int x = 0; x < w; x++)
            p[x] = (u8)(c + ((d & 1) ? (x == 1) : (y == 1)));
    }
}

/* Pipes that grow on a grid and turn at random. When the screen is full,
   it starts again. */
static void pipes(void)
{
    static u8 used[GH][GW];
    static const u8 base[NPIPE] = { C_FIRST, C_FIRST + 2, C_FIRST + 4 };
    struct { s16 x, y, d; } pp[NPIPE];
    s16 last[NPIPE][3];             /* the part of the last frame, for the other buffer */
    int parts = 0;
    for (;;) {
        for (int y = 0; y < GH; y++)
            for (int x = 0; x < GW; x++)
                used[y][x] = 0;
        u32 c[2 * NPIPE];
        for (int i = 0; i < NPIPE; i++) {
            u32 col = hue(rnd(192)), hi = col | 0x808080u;
            c[2 * i] = col;
            c[2 * i + 1] = hi;
            pp[i].x = (s16)rnd(GW);
            pp[i].y = (s16)rnd(GH);
            pp[i].d = (s16)rnd(4);
            last[i][0] = -1;
        }
        gfx_palette(c, C_FIRST, 2 * NPIPE);
        gfx_clear_both(BG);
        parts = 0;
        while (parts < GW * GH / 2) {
            if (pushed())
                return;
            u8 *buf = gfx_back();
            for (int i = 0; i < NPIPE; i++) {
                if (last[i][0] >= 0)
                    pipe_part(buf, last[i][0], last[i][1], last[i][2], base[i]);
                int d = pp[i].d;
                if (rnd(4) == 0)
                    d = (d + (rnd(2) ? 1 : 3)) & 3;
                /* Find a free direction, else jump to a new place. */
                int ok = 0;
                for (int k = 0; k < 4 && !ok; k++) {
                    int dd = (d + k) & 3;
                    int nx = pp[i].x + (dd == 0) - (dd == 2), ny = pp[i].y + (dd == 1) - (dd == 3);
                    if (nx >= 0 && ny >= 0 && nx < GW && ny < GH && !used[ny][nx]) {
                        d = dd;
                        ok = 1;
                    }
                }
                if (!ok) {
                    pp[i].x = (s16)rnd(GW);
                    pp[i].y = (s16)rnd(GH);
                    last[i][0] = -1;
                    continue;
                }
                pipe_part(buf, pp[i].x, pp[i].y, d, base[i]);
                last[i][0] = pp[i].x;
                last[i][1] = pp[i].y;
                last[i][2] = (s16)d;
                used[pp[i].y][pp[i].x] = 1;
                pp[i].x += (s16)((d == 0) - (d == 2));
                pp[i].y += (s16)((d == 1) - (d == 3));
                used[pp[i].y][pp[i].x] = 1;
                pp[i].d = (s16)d;
                parts++;
            }
            gfx_swap();
            cdi_sleep(2);           /* the pipes grow at a calm speed */
        }
        for (int t = 0; t < 100; t++) {             /* show the full screen for 2 s */
            if (pushed())
                return;
            gfx_swap();
        }
    }
}

/* ------------------------------------------------------------- flower box */

#define FB_N 4                      /* each face is FB_N x FB_N squares */
#define FB_V (FB_N + 1)             /* points on each side of a face */
#define FB_NV (6 * FB_V * FB_V)     /* points */
#define FB_NQ (6 * FB_N * FB_N)     /* squares */
#define FB_R 4096                   /* half the side of the cube (Q12) */
#define FB_D 20000                  /* the distance from the eye to the centre */
#define FB_K 236                    /* the scale of the projection */
#define FB_CX (GFX_W / 2)
#define FB_CY (GFX_H / 2)

/* Multiplies two 16-bit values to 32 bits: one muls instruction. */
#define MUL16(a, b) ((s32)(s16)(a) * (s16)(b))

/* Divides n by d with one divs instruction. The result must fit in 16
   bits. (The compiler calls a slow function for a 32-bit divide.) */
static inline s16 div16(s32 n, s16 d)
{
    __asm__("divs %2,%0" : "=d"(n) : "0"(n), "d"(d));
    return (s16)n;
}

/* sin(90 degrees * i / 64) times 16384, for i = 0 to 64. */
static const s16 qsin[65] = {
    0, 402, 804, 1205, 1606, 2006, 2404, 2801, 3196, 3590, 3981, 4370, 4756,
    5139, 5520, 5897, 6270, 6639, 7005, 7366, 7723, 8076, 8423, 8765, 9102, 9434,
    9760, 10080, 10394, 10702, 11003, 11297, 11585, 11866, 12140, 12406, 12665, 12916, 13160,
    13395, 13623, 13842, 14053, 14256, 14449, 14635, 14811, 14978, 15137, 15286, 15426, 15557,
    15679, 15791, 15893, 15986, 16069, 16143, 16207, 16261, 16305, 16340, 16364, 16379, 16384
};

/* Returns the sine of angle a (256 = a full turn) times 16384. */
static int isin(int a)
{
    a &= 255;
    if (a < 64) return qsin[a];
    if (a < 128) return qsin[128 - a];
    if (a < 192) return -qsin[a - 128];
    return -qsin[256 - a];
}

/* Returns the cosine of angle a (256 = a full turn) times 16384. */
static int icos(int a) { return isin(a + 64); }

/* Returns the integer square root of v. */
static u32 isqrt(u32 v)
{
    u32 r = 0, bit = 1u << 30;
    while (bit > v)
        bit >>= 2;
    while (bit) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else
            r >>= 1;
        bit >>= 2;
    }
    return r;
}

/* A cube with faces in a checker pattern that turns and changes its shape:
   to a ball, and to a flower with petals out from each face or in to it.
   Each face has its own colour, and the light comes from the top left. */
static void flowerbox(void)
{
    static s16 cube[FB_NV][3], ball[FB_NV][3];  /* the two shapes (Q12) */
    static u8 bump[FB_NV];          /* how far each point moves for the flower (Q8) */
    static u16 quad[FB_NQ][4];      /* the points of each square, from outside: anticlockwise */
    static u8 qcol[FB_NQ];          /* the face and the check of each square: face * 2 + check */
    static s16 rot[FB_NV][3];       /* the points after the turn */
    static s16 scr[FB_NV][2];       /* the points on the screen */
    static u8 order[FB_NQ];         /* the squares that face the eye, far ones first */
    static s32 depth[FB_NQ];
    static u8 shade[FB_NQ];
    static s16 box[2][4];           /* the area drawn in each buffer: x0, y0, x1, y1 */

    /* Make the points and the squares of the six faces. */
    int nv = 0, nq = 0;
    for (int axis = 0; axis < 3; axis++)
        for (int sign = 1; sign >= -1; sign -= 2) {
            /* u x v points out of the face. */
            int ua = (axis + 1) % 3, va = (axis + 2) % 3;
            if (sign < 0) { int k = ua; ua = va; va = k; }
            int first = nv;
            for (int j = 0; j < FB_V; j++)
                for (int i = 0; i < FB_V; i++, nv++) {
                    cube[nv][axis] = (s16)(sign * FB_R);
                    cube[nv][ua] = (s16)(-FB_R + 2 * FB_R * i / FB_N);
                    cube[nv][va] = (s16)(-FB_R + 2 * FB_R * j / FB_N);
                    u32 len = isqrt((u32)((s32)cube[nv][0] * cube[nv][0] + (s32)cube[nv][1] * cube[nv][1] +
                                          (s32)cube[nv][2] * cube[nv][2]));
                    for (int k = 0; k < 3; k++)
                        ball[nv][k] = (s16)((s32)cube[nv][k] * FB_R / (s32)len);
                    bump[nv] = (u8)((s32)isin(128 * i / FB_N) * isin(128 * j / FB_N) >> 20);
                }
            for (int j = 0; j < FB_N; j++)
                for (int i = 0; i < FB_N; i++, nq++) {
                    int p = first + j * FB_V + i;
                    quad[nq][0] = (u16)p;
                    quad[nq][1] = (u16)(p + 1);
                    quad[nq][2] = (u16)(p + 1 + FB_V);
                    quad[nq][3] = (u16)(p + FB_V);
                    qcol[nq] = (u8)((nq / (FB_N * FB_N)) * 2 + ((i + j) & 1));
                }
        }
    for (int b = 0; b < 2; b++)
        box[b][0] = -1;

    /* The direction of the light (length 256): from the top left, in front. */
    const int lx = -102, ly = 128, lz = -197;
    int ax = 0, ay = 0, az = 0, morph = 0, petal = 0, h = rnd(192), b = 0, frame = 0;
    while (!pushed()) {
        /* The colours: each face is one hue, and its checks are the hue and
           a paler hue. Each has 8 levels of light. */
        if ((frame++ & 7) == 0) {
            u32 pal[96];
            h++;
            for (int f = 0; f < 12; f++) {
                u32 c = hue(h + (f >> 1) * 32);
                if (f & 1)
                    c = ((c >> 1) & 0x7F7F7Fu) + 0x606060u;
                for (int k = 0; k < 8; k++) {
                    int lev = 56 + k * 200 / 7;
                    u32 r = ((c >> 16) & 255) * lev >> 8, g = ((c >> 8) & 255) * lev >> 8, bl = (c & 255) * lev >> 8;
                    pal[f * 8 + k] = r << 16 | g << 8 | bl;
                }
            }
            gfx_palette(pal, C_FIRST, 96);
        }

        /* The shape: s goes from the cube (0) to the ball (4096), and f moves
           the face centres out (more than 0) or in (less than 0). Q12. The
           values fit in 16 bits, so that each multiply is one muls. */
        s16 s = (s16)((16384 - icos(morph)) >> 3);
        s16 f = (s16)(MUL16(isin(petal), 2600) >> 14);
        morph += 2;
        petal += 3;

        /* The turn: z, then y, then x (Q14). */
        s16 sx = (s16)isin(ax), cx = (s16)icos(ax), sy = (s16)isin(ay), cy = (s16)icos(ay);
        s16 sz = (s16)isin(az), cz = (s16)icos(az);
        s16 sxsy = (s16)(MUL16(sx, sy) >> 14), cxsy = (s16)(MUL16(cx, sy) >> 14);
        s16 m[3][3] = {
            { (s16)(MUL16(cy, cz) >> 14), (s16)-(MUL16(cy, sz) >> 14), sy },
            { (s16)((MUL16(sxsy, cz) >> 14) + (MUL16(cx, sz) >> 14)),
              (s16)((MUL16(cx, cz) >> 14) - (MUL16(sxsy, sz) >> 14)), (s16)-(MUL16(sx, cy) >> 14) },
            { (s16)((MUL16(sx, sz) >> 14) - (MUL16(cxsy, cz) >> 14)),
              (s16)((MUL16(sx, cz) >> 14) + (MUL16(cxsy, sz) >> 14)), (s16)(MUL16(cx, cy) >> 14) },
        };
        ax += 3;
        ay += 2;
        az += 1;

        for (int i = 0; i < FB_NV; i++) {
            s16 scale = (s16)(4096 + (MUL16(f, bump[i]) >> 8));
            s16 p[3];
            for (int k = 0; k < 3; k++) {
                s16 v = (s16)(cube[i][k] + (MUL16(ball[i][k] - cube[i][k], s) >> 12));
                p[k] = (s16)(MUL16(v, scale) >> 12);
            }
            s16 r[3];
            for (int k = 0; k < 3; k++)
                r[k] = (s16)((MUL16(m[k][0], p[0]) + MUL16(m[k][1], p[1]) + MUL16(m[k][2], p[2])) >> 14);
            rot[i][0] = r[0];
            rot[i][1] = r[1];
            rot[i][2] = r[2];
            s16 zz = (s16)(r[2] + FB_D);
            scr[i][0] = (s16)(FB_CX + div16(MUL16(r[0], FB_K), zz));
            scr[i][1] = (s16)(FB_CY - div16(MUL16(r[1], FB_K), zz));
        }

        /* Find the squares that face the eye, their light and their depth. */
        int n = 0;
        for (int q = 0; q < FB_NQ; q++) {
            const s16 *p0 = rot[quad[q][0]], *p1 = rot[quad[q][1]], *p2 = rot[quad[q][2]], *p3 = rot[quad[q][3]];
            s16 ux = (s16)((p2[0] - p0[0]) >> 6), uy = (s16)((p2[1] - p0[1]) >> 6), uz = (s16)((p2[2] - p0[2]) >> 6);
            s16 vx = (s16)((p3[0] - p1[0]) >> 6), vy = (s16)((p3[1] - p1[1]) >> 6), vz = (s16)((p3[2] - p1[2]) >> 6);
            s16 nx = (s16)(MUL16(uy, vz) - MUL16(uz, vy)), ny = (s16)(MUL16(uz, vx) - MUL16(ux, vz));
            s16 nz = (s16)(MUL16(ux, vy) - MUL16(uy, vx));
            if (MUL16(nx, p0[0]) + MUL16(ny, p0[1]) + MUL16(nz, p0[2] + FB_D) >= 0)
                continue;                               /* it faces away */
            s32 len = (s32)isqrt((u32)(MUL16(nx, nx) + MUL16(ny, ny) + MUL16(nz, nz)));
            s32 dot = MUL16(nx, lx) + MUL16(ny, ly) + MUL16(nz, lz);
            int lev = 0;
            if (dot > 0 && len > 0) {
                lev = div16((dot >> 8) * 7, (s16)len);
                if (lev > 7)
                    lev = 7;
            }
            shade[q] = (u8)lev;
            depth[q] = (s32)p0[2] + p1[2] + p2[2] + p3[2];
            /* Put it in order: the far ones first. */
            int k = n++;
            while (k > 0 && depth[order[k - 1]] < depth[q]) {
                order[k] = order[k - 1];
                k--;
            }
            order[k] = (u8)q;
        }

        /* Remove what this buffer had, then draw the squares. */
        if (box[b][0] >= 0)
            gfx_fill(box[b][0], box[b][1], box[b][2] + 1 - box[b][0], box[b][3] + 1 - box[b][1], BG);
        int x0 = GFX_W, y0 = GFX_H, x1 = -1, y1 = -1;
        for (int i = 0; i < n; i++) {
            int q = order[i];
            const s16 *a = scr[quad[q][0]], *bb = scr[quad[q][1]], *c = scr[quad[q][2]], *d = scr[quad[q][3]];
            u8 col = (u8)(C_FIRST + qcol[q] * 8 + shade[q]);
            gfx_triangle(a[0], a[1], bb[0], bb[1], c[0], c[1], col);
            gfx_triangle(a[0], a[1], c[0], c[1], d[0], d[1], col);
            for (int k = 0; k < 4; k++) {
                const s16 *p = scr[quad[q][k]];
                if (p[0] < x0) x0 = p[0];
                if (p[0] > x1) x1 = p[0];
                if (p[1] < y0) y0 = p[1];
                if (p[1] > y1) y1 = p[1];
            }
        }
        if (x1 >= 0) {
            box[b][0] = (s16)(x0 < 0 ? 0 : x0);
            box[b][1] = (s16)(y0 < 0 ? 0 : y0);
            box[b][2] = (s16)(x1 >= GFX_W ? GFX_W - 1 : x1);
            box[b][3] = (s16)(y1 >= GFX_H ? GFX_H - 1 : y1);
        } else
            box[b][0] = -1;
        gfx_swap();
        b ^= 1;
    }
}

/* ------------------------------------------------------------------- menu */

struct saver { const char *name; const char *about; void (*run)(int); int arg; };

/* Runs the star field (arg is not used). */
static void run_stars(int arg) { (void)arg; starfield(); }
/* Runs polygons (arg 0) or curves (arg 1). */
static void run_trails(int arg) { trails(arg); }
/* Runs the marquee (arg is not used). */
static void run_marquee(int arg) { (void)arg; marquee(); }
/* Runs the pipes (arg is not used). */
static void run_pipes(int arg) { (void)arg; pipes(); }
/* Runs the flower box (arg is not used). */
static void run_flowerbox(int arg) { (void)arg; flowerbox(); }

static const struct saver savers[] = {
    { "Starfield", "Fly through the stars", run_stars, 0 },
    { "Polygons", "Shapes with trails of colour", run_trails, 0 },
    { "Curves", "Curves with trails of colour", run_trails, 1 },
    { "Marquee", "Text that moves across the screen", run_marquee, 0 },
    { "Pipes", "Pipes that grow on a grid", run_pipes, 0 },
    { "Flower Box", "A cube that opens like a flower", run_flowerbox, 0 },
};
#define NSAVERS ((int)(sizeof savers / sizeof savers[0]))

/* Sets the colours of the menu. */
static void menu_palette(void)
{
    static const u32 pal[] = { 0x000000, 0x000000, 0xE0E0E0, 0x707070, 0x000000, 0xFFD000 };
    gfx_palette(pal, 0, 6);
}

/* Writes the menu line of saver i to buf: a marker if it is selected, the
   name in 11 columns, then the description. */
static void menu_line(char *buf, int i, int selected)
{
    char *p = buf;
    *p++ = selected ? '>' : ' ';
    *p++ = ' ';
    const char *n = savers[i].name;
    int k = 0;
    while (n[k])
        *p++ = n[k++];
    for (; k < 11; k++)
        *p++ = ' ';
    for (const char *a = savers[i].about; *a && p < buf + 46; a++)
        *p++ = *a;
    *p = 0;
}

/* Shows the menu until the player selects a saver. Returns its number.
   All the text is labels, so a frame draws only the lines that change,
   and the loop reads the controller often. */
static int menu(int sel)
{
    char buf[48];
    menu_palette();
    blank();
    for (;;) {
        pad_read();
        u16 now = pad_pressed();
        if (now & PAD_UP)
            sel = (sel + NSAVERS - 1) % NSAVERS;
        if (now & PAD_DOWN)
            sel = (sel + 1) % NSAVERS;
        if (now & PAD_B1)
            return sel;
        gfx_restore();
        gfx_label(0, 48, 28, "Screen savers", C_TITLE, 3);
        for (int i = 0; i < NSAVERS; i++) {
            menu_line(buf, i, i == sel);
            gfx_label(1 + i, 40, 80 + i * 26, buf, i == sel ? C_TITLE : C_TEXT, 1);
        }
        gfx_label(10, 48, 228, "Up and down: select a saver", C_DIM, 1);
        gfx_label(11, 48, 240, "Button 1: start", C_DIM, 1);
        gfx_label(12, 48, 252, "A button in a saver: back to this menu", C_DIM, 1);
        gfx_swap();
    }
}

/* Shows the menu and runs the savers that the player selects. */
int main(void)
{
    if (gfx_init())
        return 1;
    seed ^= cdi_ticks();
    int sel = 0;
#ifdef SAVER_FIRST
    /* A test build starts saver SAVER_FIRST before it shows the menu. */
    sel = SAVER_FIRST;
    menu_palette();
    blank();
    savers[sel].run(savers[sel].arg);
#endif
    for (;;) {
        sel = menu(sel);
        blank();
        savers[sel].run(savers[sel].arg);
    }
}
