/*
 * super.c - the MPEG cartridge: the calls that run in supervisor mode.
 *
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 the CD-i toolkit's authors
 * Copyright (c) 2026 clang-retro contributors
 *
 * The Digital Video Cartridge has a video decoder and an audio decoder.
 * Each 2324-byte MPEG pack goes to a decoder by DMA channel 1 of the
 * 68070, which works only in supervisor mode. linea.S runs these
 * functions in supervisor mode (line-A calls 0xA000 to 0xA002).
 * See docs/hardware.md.
 */
#include "internal.h"

#define REG8(a)  (*(volatile u8 *)(a))
#define REG16(a) (*(volatile u16 *)(a))
#define REG32(a) (*(volatile u32 *)(a))

/* The video decoder. */
#define FMV_TCL    0xE04058
#define FMV_STS    0xE0405E
#define FMV_IER    0xE04060
#define FMV_SCRPOS 0xE04074
#define FMV_DECWIN 0xE04078
#define FMV_DECOFF 0xE0407C
#define FMV_PICS   0xE040A4
#define FMV_SYSCMD 0xE040C0
#define FMV_STRM   0xE040C4
#define FMV_VIDCMD 0xE040C2
/* The audio decoder. */
#define FMA_CMD    0xE03000
#define FMA_STRM   0xE03008
#define FMA_IER    0xE0301C
/* DMA channel 1 of the 68070. */
#define DMA1_CSR   0x80004040
#define DMA1_DCR   0x80004044
#define DMA1_OCR   0x80004045
#define DMA1_SCR   0x80004046
#define DMA1_CCR   0x80004047
#define DMA1_MTC   0x8000404A
#define DMA1_MAC   0x8000404C
/* The cells of the play control list (PCL). */
#define PCLSZ    28
#define PCL_CTRL 0
#define PCL_BUF  10
#define PCL_CNT  24

void kit_install(void);
int  kit_linea_0(void);
int  kit_linea_1(void);
int  kit_linea_2(void);
int  kit_bus_probe(volatile void *addr);
int  kit_linea_call(int n);

/* Resets the two decoders and sets the window of the video decoder. */
static void fmv_init(void)
{
    REG16(FMV_SYSCMD) = 0x2000;
    REG16(FMV_SYSCMD) = 0x0100;
    REG16(FMV_SYSCMD) = 0x1000;
    REG16(FMV_IER) = 0;
    REG16(FMA_CMD) = 0x0001;        /* audio decoder: stop, make empty */
    REG16(FMA_STRM) = 0;            /* audio stream 0 (packets 0xC0) */
    REG16(FMA_IER) = 0;
    REG32(FMV_DECOFF) = 0;
    REG32(FMV_DECWIN) = kit_st.decwin;
    REG32(FMV_SCRPOS) = kit_st.scrpos;
    REG16(FMV_VIDCMD) = 0x0008;
    REG16(FMV_STRM) = 0;            /* video stream 0 (packets 0xE0) */
    kit_st.vstream = 0xE0;
    kit_st.play = 0;
    kit_st.init = 1;
}

/* Sends one 2324-byte MPEG pack to the cartridge by DMA channel 1: an
   audio packet (stream 0xC0 to 0xDF) to the audio decoder, all else to the
   video decoder. */
static void send_pack(u8 *buf)
{
    /* The stream id after the pack header, and after the system header if
       there is one. */
    u8 id = buf[15];
    if (id == 0xBB) {
        u16 skip = 18 + *(u16 *)(buf + 16);
        id = skip + 4 <= 2324 ? buf[skip + 3] : 0;
    }
    REG8(DMA1_CSR) = 0xFF;
    REG32(DMA1_MAC) = (u32)buf;
    REG16(DMA1_MTC) = 2324 / 2;
    REG8(DMA1_SCR) = 0x04;
    REG8(DMA1_OCR) = 0x12;
    REG8(DMA1_DCR) = 0x30;
    REG8(DMA1_CCR) = 0x80;
    if ((id & 0xE0) == 0xC0) {
        REG16(FMA_CMD) = 0x8000;
    } else {
        /* The video decoder takes only one video stream (0xE0 to 0xEF).
           A still picture can be on stream 0xE1 or 0xE2. */
        if ((id & 0xF0) == 0xE0 && id != kit_st.vstream) {
            kit_st.vstream = id;
            REG16(FMV_STRM) = id & 0x0F;
        }
        REG16(FMV_SYSCMD) = 0x8000;
    }
    u32 t = 200000;
    while (!(REG8(DMA1_CSR) & 0x80) && --t)
        ;
    if (!t)
        kit_st.waits++;
}

/* Gives each sector that is in the rings to the cartridge. The rings are
   taken in turn, so that video and audio stay together. A sector that is
   not an MPEG pack (an empty sector) is dropped. A sector shorter than a
   pack (an audio sector has 2304 bytes) is filled with zeros. Tells the
   video decoder to play when it has 5 pictures, or 1 for a still picture
   that has all come. */
static void feed(void)
{
    if (!kit_st.init)
        return;
    int idle = 0, r = 0, left = 64;             /* (at most 64 sectors a call) */
    while (idle < KIT_RINGS && left > 0) {
        struct kit_ring *g = &kit_st.ring[r];
        r = (r + 1) % KIT_RINGS;
        u8 *c = g->npcl ? g->pcl + g->idx * PCLSZ : 0;
        if (!c || !(c[PCL_CTRL] & 1)) {         /* the cell is not filled */
            idle++;
            continue;
        }
        if (!(REG16(FMV_STS) & 0x2000))         /* the decoder is full */
            break;
        idle = 0;
        left--;
        u8 *buf = *(u8 **)(c + PCL_BUF);
        for (u32 n = *(u32 *)(c + PCL_CNT); n < 2324; n++)
            buf[n] = 0;
        if (buf[0] == 0 && buf[1] == 0 && buf[2] == 1 && buf[3] == 0xBA)
            send_pack(buf);
        *(u32 *)(c + PCL_CNT) = 0;
        c[PCL_CTRL] = 0;                        /* the cell goes back to the driver */
        kit_st.fed++;
        g->idx = (g->idx + 1) & (g->npcl - 1);
    }
    u16 pics = REG16(FMV_PICS);
    if (!kit_st.play && (pics >= 5 || (kit_st.still == 2 && pics >= 1))) {
        REG16(FMV_SYSCMD) = 0x0008;
        REG16(FMV_VIDCMD) = 0x0420;
        kit_st.play = 1;
    }
}

/* Runs line-A call n in supervisor mode (from linea.S). Returns d0. */
int kit_linea_call(int n)
{
    switch (n) {
    case 0:
        feed();
        return 0;
    case 1:
        fmv_init();
        return 0;
    case 2:
        return kit_bus_probe((volatile void *)FMV_STS);
    }
    return 0;
}

/* Installs the line-A handler one time. */
static void install(void)
{
    static int done;
    if (!done) {
        kit_install();
        done = 1;
    }
}

/* Gives the sectors in the ring to the MPEG cartridge. */
void kit_feed(void)
{
    install();
    kit_linea_0();
}

/* Resets the MPEG decoders for a new stream. */
void kit_mpeg_reset(void)
{
    install();
    kit_linea_1();
}

/* Returns 1 if the MPEG cartridge is in the player, else 0. */
int kit_probe(void)
{
    install();
    return kit_linea_2();
}

/* Returns the time code of the MPEG picture (hours, minutes, seconds and
   pictures, from the group-of-pictures headers). */
u32 kit_mpeg_timecode(void)
{
    return REG32(FMV_TCL);
}
