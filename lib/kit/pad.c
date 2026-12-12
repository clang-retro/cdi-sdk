/*
 * pad.c - the CD-i controller as a joypad.
 *
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 the CD-i toolkit's authors
 * Copyright (c) 2026 clang-retro contributors
 *
 * The CD-i controller is a pointing device (thumbpad, joystick or mouse)
 * with two buttons. pad_read() makes it a joypad: after each read it puts
 * the pointer back in the centre, so the movement since the last read
 * gives the directions. A direction stays on for some reads after the last
 * movement, so a steady push does not flicker when the controller reports
 * less often than once a frame.
 *
 * The pointer manager (/ptr) has I$GetStt and I$SetStt code SS_PT (0x59):
 * PT_Coord (0) gives the buttons in d0 (bit 0 = button 1, bit 1 = button 2)
 * and x:y in d1. PT_Pos (3) moves the pointer to d3 = x:y.
 */
#include "internal.h"

#define SS_PT    0x59
#define PT_COORD 0
#define PT_POS   3
#define CX       360    /* the centre, in pointer units */
#define CY       240
#define DEAD     1      /* movement up to this is not a direction */
#define HOLD     4      /* reads that a direction stays on */

static int pad_path = -1;
static u16 pad_last, pad_new, pad_hold, pad_dirs;

/* Puts the pointer back in the centre. */
static void pad_centre(void)
{
    struct kit_regs r = { (u32)pad_path, SS_PT, PT_POS, ((u32)CX << 16) | CY, 0, 0 };
    kit_setstt(&r);
}

/* Opens the pointer device. Returns 0, or -1 if it does not open. */
int pad_init(void)
{
    if (pad_path < 0)
        pad_path = kit_open("/ptr", 1);
    if (pad_path < 0)
        return -1;
    pad_hold = pad_dirs = 0;
    pad_centre();
    return 0;
}

/* Reads the controller (once a frame). Returns the PAD_ bits that are on. */
u16 pad_read(void)
{
    struct kit_regs r = { (u32)pad_path, SS_PT, PT_COORD, 0, 0, 0 };
    if (pad_path < 0 || kit_getstt(&r) < 0) {
        pad_new = pad_last = 0;
        return 0;
    }
    u16 bits = 0;
    if ((r.d0 & 3) == 3)
        bits |= PAD_B12;
    else {
        if (r.d0 & 1)
            bits |= PAD_B1;
        if (r.d0 & 2)
            bits |= PAD_B2;
    }
    int dx = (s16)(r.d1 >> 16) - CX, dy = (s16)r.d1 - CY;
    u16 dirs = 0;
    if (dx < -DEAD)
        dirs |= PAD_LEFT;
    if (dx > DEAD)
        dirs |= PAD_RIGHT;
    if (dy < -DEAD)
        dirs |= PAD_UP;
    if (dy > DEAD)
        dirs |= PAD_DOWN;
    if (dirs) {
        pad_dirs = dirs;
        pad_hold = HOLD;
        pad_centre();
        bits |= dirs;
    } else if (pad_hold) {
        pad_hold--;
        bits |= pad_dirs;
    }
    pad_new = bits & (u16)~pad_last;
    pad_last = bits;
    return bits;
}

/* Returns the PAD_ bits that came on at the last pad_read(). */
u16 pad_pressed(void)
{
    return pad_new;
}
