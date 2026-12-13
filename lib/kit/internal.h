/*
 * internal.h - declarations that the files of libcdi share (not for programs).
 *
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 the CD-i toolkit's authors
 * Copyright (c) 2026 clang-retro contributors
 */
#ifndef CDI_KIT_INTERNAL_H
#define CDI_KIT_INTERNAL_H

#include <cdi.h>

/* The registers of an I$GetStt or I$SetStt call: d0 = path, d1 = code. */
struct kit_regs { u32 d0, d1, d2, d3, d4, a0; };

/* os9k.c: small OS-9 calls. They return -1 (or 0 for a pointer) for an error. */
void *kit_srqmem(u32 size);
void *kit_srqcmem(u32 size, u32 type);
int   kit_srtmem(void *p, u32 size);
int   kit_open(const char *name, int mode);
int   kit_close(int path);
s32   kit_read(int path, void *buf, u32 n);
int   kit_seek(int path, u32 pos);
s32   kit_size(int path);
void  kit_sleep(u32 ticks);
u32   kit_time(u16 *rate);
int   kit_setstt(struct kit_regs *r);
int   kit_getstt(struct kit_regs *r);

/* blit.c: the inner loops of the drawing functions. */
void cdi_fill(void *dst, u32 bytes, u32 value);
void cdi_fill_rect(u8 *dst, int w, int h, u32 value);
void cdi_copy(const u8 *src, int srcw, u8 *dst, int w, int h);
void cdi_runs(const u8 *src, const u16 *runs, u8 *dst, int h, int srcw);
void cdi_trap(u8 *row, int h, s32 xa, s32 da, s32 xb, s32 db, u32 value);

/* video.c: the buffer that the program draws into (0 or 1). */
int kit_back_index(void);

/* A ring of play control list (PCL) cells, one sector each. */
struct kit_ring {
    u8 *pcl;      /* the cells */
    u16 idx;      /* the next cell to look at */
    u16 npcl;     /* cells in the ring (a power of 2), or 0 when not used */
};

/* The stream state that the supervisor code uses (super.c). */
#define KIT_RINGS 2
struct kit_stream {
    struct kit_ring ring[KIT_RINGS];    /* 0: video or data sectors; 1: audio sectors */
    u16 play;     /* 1 when the video decoder plays */
    u16 still;    /* 1: a still picture; 2: it has all come, show it */
    u8  vstream;  /* the video stream that the decoder takes (0xE0..0xEF) */
    u16 init;     /* 1 when feeding is on */
    u32 fed;      /* sectors given to the cartridge */
    u32 waits;    /* DMA time-outs */
    u32 decwin;   /* decoder window: lines << 16 | width */
    u32 scrpos;   /* picture position on the screen: y << 16 | x */
    u16 ended;    /* (not used) */
    u16 mpeg;     /* 1 when this stream goes to the cartridge */
};
extern struct kit_stream kit_st;

/* super.c: the calls that must run in supervisor mode. */
void kit_feed(void);
void kit_mpeg_reset(void);
int  kit_probe(void);
u32  kit_mpeg_timecode(void);

/* crash.c: shows the crash screen. It does not return. */
void kit_crash_screen(int type, u32 sr, u32 pc);

#endif
