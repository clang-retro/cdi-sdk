/*
 * sscdi.c - the common layer of the OpenGL screen savers of the Win32
 * SDK, for the CD-i. It replaces the SCRSAVE/COMMON code of the SDK.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * Copyright (c) 2026 clang-retro contributors
 *
 * The program starts here (main). It asks the saver for its context
 * (ss_Init), makes a softgl context in the size of the floater, and
 * calls the saver's init function. Then, for each frame, it calls the
 * saver's update function, changes the 32-bit frame to the colours of
 * the CD-i screen (a 6 x 6 x 6 colour cube with an ordered dither), and
 * shows it at the floater's position. A button stops the program.
 *
 * The settings that the saver reads from the registry come from
 * SSCDI_SETTINGS: pairs { name, value } that the build gives (for
 * example a lower complexity, because the CD-i is slow).
 */
#include <cdi.h>
#include <stdlib.h>
#include <string.h>
#include <GL/gl.h>
#include <softgl.h>
#include "sscommon.h"

#ifdef SSCDI_DEBUG
#include <stdio.h>
#define DBG(...) (fprintf(stderr, __VA_ARGS__), fflush(stderr))
#else
#define DBG(...) ((void)0)
#endif

#define BG 1                        /* the background: black (colour 0 is transparent) */
#define CUBE 20                     /* the first colour of the 6 x 6 x 6 colour cube */

HINSTANCE hMainInstance;

static SSINITPROC init_func;
static SSUPDATEPROC update_func;

/* The registry of the CD-i: the settings that the build gives. */
static const int settings[][2] = {
#ifdef SSCDI_SETTINGS
    SSCDI_SETTINGS,
#endif
    { -1, 0 }
};

/* Keeps the saver's init function. */
void ss_InitFunc(SSINITPROC f) { init_func = f; }
/* Keeps the saver's update function. */
void ss_UpdateFunc(SSUPDATEPROC f) { update_func = f; }
/* Gives TRUE: softgl has OpenGL 1.1 (and more). */
BOOL ss_fOnGL11(void) { return TRUE; }
/* Gives TRUE: the settings are always there. */
BOOL ss_RegistrySetup(HINSTANCE h, int section, int file) { (void)h; (void)section; (void)file; return TRUE; }

/* Gives the setting name from SSCDI_SETTINGS, or def if it is not there. */
int ss_GetRegistryInt(int name, int def)
{
    for (int i = 0; settings[i][0] >= 0; i++)
        if (settings[i][0] == name)
            return settings[i][1];
    return def;
}

/* Does nothing: the CD-i keeps no settings. */
void ss_WriteRegistryInt(int name, int value) { (void)name; (void)value; }

/* Does nothing (no dialog boxes). */
void ss_SetupTrackbar(HWND d, int id, int lo, int hi, int step, int page, int pos)
{
    (void)d; (void)id; (void)lo; (void)hi; (void)step; (void)page; (void)pos;
}

/* Gives 0 (no dialog boxes). */
int ss_GetTrackbarPos(HWND d, int id) { (void)d; (void)id; return 0; }

/* The dither: for each of the 4 x 4 places of a Bayer matrix and each
   value of a channel, the level (0 to 5) times 36, 6 and 1. */
static u8 (*dr)[256], (*dg)[256], (*db)[256];

/* Fills the dither tables and loads the colour cube into the palette.
   The tables are in the heap, because the data area of an OS-9
   program can be at most 64K. Gives 0 on success. */
static int colours_init(void)
{
    u8 (*t3)[256] = malloc(3 * 16 * 256);
    if (!t3)
        return -1;
    dr = t3;
    dg = t3 + 16;
    db = t3 + 32;
    static const u8 bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    for (int t = 0; t < 16; t++)
        for (int v = 0; v < 256; v++) {
            int lev = (v * 5 * 16 + bayer[t] * 255 + 127) / (255 * 16);
            if (lev > 5)
                lev = 5;
            dr[t][v] = (u8)(lev * 36);
            dg[t][v] = (u8)(lev * 6);
            db[t][v] = (u8)lev;
        }
    static u32 pal[216];
    for (int i = 0; i < 216; i++)
        pal[i] = (u32)(i / 36 * 51) << 16 | (u32)(i / 6 % 6 * 51) << 8 | (u32)(i % 6 * 51);
    gfx_palette(pal, CUBE, 216);
    static const u32 black = 0;
    gfx_palette(&black, BG, 1);
    return 0;
}

/* Writes the frame (w x h pixels of 0xAARRGGBB) to the back buffer at x, y. */
static void show(const u32 *src, int w, int h, int x, int y)
{
    u8 *dst = gfx_back() + y * GFX_W + x;
    for (int j = 0; j < h; j++, dst += GFX_W) {
        int row = (j & 3) * 4;
        for (int i = 0; i < w; i++) {
            u32 p = *src++;
            int t = row + (i & 3);
            dst[i] = (u8)(CUBE + dr[t][(u8)(p >> 16)] + dg[t][(u8)(p >> 8)] + db[t][(u8)p]);
        }
    }
}

/* Fills w x h pixels at x, y of the back buffer with colour c. */
static void fill(int x, int y, int w, int h, u8 c)
{
    u8 *dst = gfx_back() + y * GFX_W + x;
    for (; h > 0; h--, dst += GFX_W)
        memset(dst, c, (size_t)w);
}

/* The state of the random numbers. */
static u32 seed = 1995;

/* Gives a random number from 0 to 1. */
static float frand(void)
{
    seed = seed * 1103515245u + 12345u;
    return (float)((seed >> 16) & 0x7FFF) / 32767.0f;
}

/* Gives 1 if the player pushed a button since the last frame. */
static int pushed(void)
{
    pad_read();
    return (pad_pressed() & (PAD_B1 | PAD_B2 | PAD_B12)) != 0;
}

/* Starts the saver, and shows its frames until the player pushes a button. */
int main(void)
{
    DBG("sscdi: start\n");
    if (gfx_init())
        return 1;
    seed ^= cdi_ticks();
    gfx_background(0, BG);
    gfx_clear_both(BG);
    if (colours_init())
        return 1;

    SSContext *ssc = ss_Init();
    if (!ssc)
        return 1;

    /* The size and the speed of the floater. */
    ISIZE screen = { GFX_W, GFX_H };
    CHILD_INFO child = { { GFX_W, GFX_H }, { { 0, 0 }, { 0, 0 } } };
    if (ssc->bFloater && ssc->floaterInfo.ChildSizeFunc)
        ssc->floaterInfo.ChildSizeFunc(&screen, &child);
    int w = child.size.width, h = child.size.height;
    if (w < 8 || w > GFX_W) w = GFX_W;
    if (h < 8 || h > GFX_H) h = GFX_H;
    int moves = ssc->bFloater && ssc->floaterInfo.bMotion;

    u32 *frame = malloc((size_t)w * h * 4);
    sgl_context *ctx = sgl_create_context(NULL);
    DBG("sscdi: floater %d x %d, frame %p, context %p\n", w, h, (void *)frame, (void *)ctx);
    if (!frame || !ctx || !sgl_set_buffer(ctx, w, h, frame, w) || !sgl_make_current(ctx))
        return 1;
    glViewport(0, 0, w, h);
    if (init_func)
        init_func(ssc->data);
    DBG("sscdi: init done\n");

    float fx = (float)(GFX_W - w) / 2, fy = (float)(GFX_H - h) / 2;
    float vx = child.motionInfo.posInc.x, vy = child.motionInfo.posInc.y;
    int old[2][2] = { { -1, 0 }, { -1, 0 } };      /* where each buffer has the frame */
    int b = 0;
#ifdef SSCDI_DEBUG
    u32 t0 = cdi_ticks();
    int frames = 0;
#endif
    while (!pushed()) {
        if (update_func)
            update_func(ssc->data);
        glFinish();
#ifdef SSCDI_DEBUG
        if (++frames % 8 == 0)
            DBG("sscdi: %d frames in %lu ticks\n", frames, (unsigned long)(cdi_ticks() - t0));
#endif
        int x = (int)fx, y = (int)fy;
        /* Remove the old frame where the new one does not cover it. */
        if (old[b][0] >= 0) {
            int ox = old[b][0], oy = old[b][1];
            if (oy < y) fill(ox, oy, w, y - oy, BG);
            if (oy > y) fill(ox, y + h, w, oy - y, BG);
            if (ox < x) fill(ox, oy, x - ox, h, BG);
            if (ox > x) fill(x + w, oy, ox - x, h, BG);
        }
        show(frame, w, h, x, y);
        old[b][0] = x;
        old[b][1] = y;
        gfx_swap();
        b ^= 1;
        if (moves) {
            /* Move, and bounce at the edges with a small random change of speed. */
            fx += vx;
            fy += vy;
            if (fx < 0 || fx > GFX_W - w) {
                vx = (vx < 0 ? 1 : -1) * (child.motionInfo.posInc.x + frand() * child.motionInfo.posIncVary.x);
                fx = fx < 0 ? 0 : (float)(GFX_W - w);
            }
            if (fy < 0 || fy > GFX_H - h) {
                vy = (vy < 0 ? 1 : -1) * (child.motionInfo.posInc.y + frand() * child.motionInfo.posIncVary.y);
                fy = fy < 0 ? 0 : (float)(GFX_H - h);
            }
        }
    }
    return 0;
}
