/*
 * stream.c - real-time files: playing straight off the disc
 *
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 the CD-i toolkit's authors
 * Copyright (c) 2026 clang-retro contributors
 *
 * SS_PLAY starts the CD drive on a file; it delivers the sectors at the
 * disc's speed (75 a second) while the program runs:
 * - ADPCM audio sectors (channel 0) go straight to the audio processor,
 * which plays them (PCB_AChan);
 * - data sectors (channel 0) go into a ring of buffers (the play control
 * list, PCL). For an MPEG stream they are MPEG packs, which crt0.s's
 * feed hands to the cartridge's decoders by DMA: video packets to the
 * video decoder, audio packets (0xC0) to its audio decoder. The feed
 * runs from stream_feed() and while gfx_swap() waits for the next
 * field; the ring (32 sectors, 0.43 s) covers a slow frame.
 * Sector channels 1..31 are left out, so mkstream.py's padding (channel
 * 31) costs nothing.
 */
#include "internal.h"

#define SS_PLAY  0x2D
#define SS_ABORT 0x31
#define NPCL     32                 /* cells of ring 0 (video or data) */
#define NPCL_A   16                 /* cells of ring 1 (audio) */
#define PCLSZ    28
#define BUFSZ    2336

struct kit_stream kit_st;
static u8  *ring;                   /* ring 0: the PCL cells, then their buffers */
static u8  *ring_a;                 /* ring 1, for stream_play_part */
static int  path = -1;
static u32  cell;                   /* the PCB's pointer to the first cell */
static u32  cil_v[32], cil_a[32];   /* channel index lists of stream_play_part */
static u8   pcb[32];
static u32  t_start, t_len;         /* when it started; its length in ticks */
static u32  last_fed, t_fed;        /* sectors fed, and when that last changed */
static u32  t_first;                /* when the first sector came (0: not yet) */
static int  timed;                  /* 1: the play ends after t_len from t_first */

/* Writes the long v at p. */
static void set_l(u8 *p, u32 v) { *(u32 *)p = v; }
/* Writes the word v at p. */
static void set_w(u8 *p, u16 v) { *(u16 *)p = v; }

/* Sets where the MPEG picture goes on the screen. */
void stream_window(int x, int y, int w, int h)
{
    kit_st.scrpos = ((u32)y << 16) | (u16)x;
    kit_st.decwin = ((u32)h << 16) | (u16)w;
}

/* Gets the memory of a ring of n cells. Returns 0 if there is not enough. */
static u8 *ring_alloc(int n)
{
    return mem_alloc(n * PCLSZ + n * BUFSZ + 16);
}

/* Gets the memory of ring 0. Returns 0 or -1. */
static int ring_init(void)
{
    if (!ring) ring = ring_alloc(NPCL);
    if (!ring) return -1;
    if (!kit_st.decwin) stream_window(16, 0, 352, 280);
    return 0;
}

/* Makes a ring of n play control list cells empty and gives it to the feed
   as ring number r. */
static void ring_reset(int r, u8 *pcl, int n)
{
    u32 buf = ((u32)pcl + n * PCLSZ + 15) & ~15u;
    for (int i = 0; i < n; i++) {
        u8 *c = pcl + i * PCLSZ;
        for (int k = 0; k < PCLSZ; k++) c[k] = 0;
        set_w(c + 4, 0);                            /* PCL_Sig: none (see below) */
        set_l(c + 6, (u32)(pcl + ((i + 1) % n) * PCLSZ));   /* PCL_Nxt */
        set_l(c + 10, buf + (u32)i * BUFSZ);        /* PCL_Buf */
        set_l(c + 14, 1);                           /* PCL_BufSz: 1 sector */
    }
    kit_st.ring[r].pcl = pcl;
    kit_st.ring[r].idx = 0;
    kit_st.ring[r].npcl = (u16)n;
}

/* Gets ready to play: stops the stream that plays, resets the decoders
   and opens the file. Returns 0 or -1. */
static int start(const char *name, int flags, int rings)
{
    stream_stop();
    if (ring_init() < 0) return -1;
    if (rings > 1 && !ring_a) ring_a = ring_alloc(NPCL_A);
    if (rings > 1 && !ring_a) return -1;
    if ((flags & STREAM_MPEG) && !cdi_has_mpeg()) flags &= ~STREAM_MPEG;
    ring_reset(0, ring, NPCL);
    if (rings > 1) ring_reset(1, ring_a, NPCL_A);
    else kit_st.ring[1].npcl = 0;
    kit_st.fed = 0;
    kit_st.ended = 0;
    kit_st.still = (flags & STREAM_STILL) ? 1 : 0;
    kit_st.mpeg = (flags & STREAM_MPEG) != 0;
    if (kit_st.mpeg) kit_mpeg_reset(); else kit_st.init = 0;
    path = kit_open(name, 1);
    if (path < 0) { kit_st.init = 0; return -1; }
    for (int k = 0; k < 32; k++) pcb[k] = 0;
    set_l(pcb + 4, 0x7FFFFFFF);                     /* PCB_Rec: all of it */
    return 0;
}

/* Starts the play that the PCB describes, from byte pos of the file, for
   sectors sectors (0: to the end of the file). Returns 0 or -1. */
static int run(u32 pos, u32 sectors)
{
    /* how long it plays: its sectors (a real-time file's size counts 2048
     * bytes a sector) at 75 a second */
    if (!sectors) {
        s32 size = kit_size(path);
        sectors = size > (s32)pos ? (u32)(size - (s32)pos) / 2048 : 0;
    }
    t_len = sectors * cdi_tick_rate() / 75;
    t_start = t_fed = cdi_ticks();
    last_fed = 0;
    t_first = 0;
    kit_seek(path, pos);
    struct kit_regs r = { (u32)path, SS_PLAY, 0, 0, 0, (u32)pcb };
    if (kit_setstt(&r) < 0) { kit_close(path); path = -1; kit_st.init = 0; return -1; }
    return 0;
}

/* Starts to play a real-time file from the disc. Returns 0 or -1. */
int stream_play(const char *name, int flags)
{
    if (start(name, flags & ~STREAM_STILL, 1) < 0) return -1;
    timed = 0;
    /* the play control block. No signals are asked for (the library uses
     * none, which keeps programs simple): the end is noticed by time, and
     * for MPEG by the sectors stopping */
    cell = (u32)ring;
    set_l(pcb + 8, 1);                              /* PCB_Chan: channel 0 */
    set_w(pcb + 12, (flags & STREAM_ADPCM) ? 1 : 0);    /* PCB_AChan */
    set_l(pcb + 22, kit_st.mpeg ? (u32)&cell : 0);  /* PCB_Data: the ring */
    return run(0, 0);
}

/* Starts to play a part of a real-time file whose MPEG sectors have the
   video and the audio submodes (as on a Video CD). Returns 0 or -1. */
int stream_play_part(const char *name, u32 first, u32 sectors, u32 channels, int flags)
{
    if (start(name, flags, 2) < 0) return -1;
    /* SS_Play reads to the end of the file: a part that ends before it
     * ends by time, from its first sector */
    timed = sectors != 0;
    for (int ch = 0; ch < 32; ch++) {
        int on = kit_st.mpeg && ((channels >> ch) & 1);
        cil_v[ch] = on ? (u32)ring : 0;
        cil_a[ch] = on ? (u32)ring_a : 0;
    }
    set_l(pcb + 8, channels);                       /* PCB_Chan */
    set_w(pcb + 12, (flags & STREAM_ADPCM) ? (u16)channels : 0);    /* PCB_AChan */
    set_l(pcb + 14, (u32)cil_v);                    /* PCB_Video: ring 0 */
    set_l(pcb + 18, (u32)cil_a);                    /* PCB_Audio: ring 1 */
    return run(first * 2048, sectors);
}

/* Gives the sectors that came from the disc to the MPEG cartridge. */
void stream_feed(void)
{
    if (path >= 0 && kit_st.mpeg) kit_feed();
}

/* Stops the stream. */
void stream_stop(void)
{
    if (path < 0) return;
    kit_st.init = 0;                /* no feeding from the signal meanwhile */
    if (kit_st.mpeg) *(volatile u16 *)0xE03000 = 1;     /* MPEG audio off */
    struct kit_regs r = { (u32)path, SS_ABORT, 0, 0, 0, 0 };
    kit_setstt(&r);                 /* (an error just means it had ended) */
    kit_close(path);
    path = -1;
    kit_st.mpeg = 0;
}

/* Returns 1 when all of the file has played, else 0. */
int stream_ended(void)
{
    if (path < 0) return 1;
    u32 now = cdi_ticks(), rate = cdi_tick_rate();
    if (now < t_start) t_start = t_fed = now;       /* (the clock wrapped) */
    if (kit_st.mpeg) {
        /* MPEG: over when it has played its length, or no sector has come
         * for a second after some had */
        if (kit_st.fed != last_fed) {
            if (!last_fed) t_first = now ? now : 1;
            last_fed = kit_st.fed;
            t_fed = now;
        }
        int over = (last_fed && now - t_fed > rate) || now - t_start > t_len + 3 * rate
                || (timed && t_first && now - t_first >= t_len);
        if (over && kit_st.still == 1) {
            /* all of the still picture has come: show it */
            kit_st.still = 2;
            kit_feed();
        }
        return over;
    }
    return now - t_start > t_len + rate * 3 / 4;    /* (the drive takes a moment to start) */
}
/* Returns the time code of the MPEG picture. */
u32 stream_timecode(void) { return kit_st.mpeg ? kit_mpeg_timecode() : 0; }
/* Returns the number of MPEG sectors given to the cartridge. */
u32 stream_sectors(void) { return kit_st.fed; }
