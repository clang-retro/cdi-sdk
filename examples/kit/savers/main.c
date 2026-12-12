/*
 * savers - screen savers for the CD-i, with a menu to select one.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * Copyright (c) 2026 clang-retro contributors
 *
 * Our versions of the classic screen saver effects: a star field,
 * polygons with trails, curves with trails, a marquee and pipes. The menu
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

static const struct saver savers[] = {
    { "Starfield", "Fly through the stars", run_stars, 0 },
    { "Polygons", "Shapes with trails of colour", run_trails, 0 },
    { "Curves", "Curves with trails of colour", run_trails, 1 },
    { "Marquee", "Text that moves across the screen", run_marquee, 0 },
    { "Pipes", "Pipes that grow on a grid", run_pipes, 0 },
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
    for (;;) {
        sel = menu(sel);
        blank();
        savers[sel].run(savers[sel].arg);
    }
}
