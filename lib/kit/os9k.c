/*
 * os9k.c - the OS-9 calls of libcdi, on the system calls of cdi-sdk.
 *
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 clang-retro contributors
 */
#include "internal.h"
#include <os9.h>
#include <os9calls.h>

/* Gets size bytes of memory from OS-9. Returns 0 if there is not enough. */
void *kit_srqmem(u32 size)
{
    unsigned long got;
    void *p;
    return os9_srqmem(size, &got, &p) ? 0 : p;
}

/* Gets size bytes of memory of a type (0x80: video bank 1). Returns 0 if
   there is not enough. */
void *kit_srqcmem(u32 size, u32 type)
{
    unsigned long got;
    void *p;
    return os9_srqcmem(size, type, &got, &p) ? 0 : p;
}

/* Gives back memory from kit_srqmem or kit_srqcmem. Returns 0 or -1. */
int kit_srtmem(void *p, u32 size)
{
    return os9_srtmem(size, p) ? -1 : 0;
}

/* Opens a file or device (mode 1 read, 2 write, 3 both). Returns the path
   number or -1. */
int kit_open(const char *name, int mode)
{
    unsigned short path;
    return os9_open((unsigned char)mode, name, &path, 0) ? -1 : path;
}

/* Closes a path. Returns 0 or -1. */
int kit_close(int path)
{
    return os9_close((unsigned short)path) ? -1 : 0;
}

/* Reads up to n bytes. Returns the number of bytes read or -1. */
s32 kit_read(int path, void *buf, u32 n)
{
    unsigned long done;
    return os9_read((unsigned short)path, n, buf, &done) ? -1 : (s32)done;
}

/* Sets the file position. Returns 0 or -1. */
int kit_seek(int path, u32 pos)
{
    return os9_seek((unsigned short)path, pos) ? -1 : 0;
}

/* Returns the size of the file on path, or -1. */
s32 kit_size(int path)
{
    unsigned long size;
    return os9_gs_size((unsigned short)path, &size) ? -1 : (s32)size;
}

/* Sleeps for ticks (0: until a signal; 1: gives up the time slice). */
void kit_sleep(u32 ticks)
{
    os9_sleep(ticks, 0);
}

/* Returns a clock in ticks (seconds of the day modulo 4096, times the tick
   rate, plus the tick). Writes the ticks in a second to *rate if rate is
   not null. */
u32 kit_time(u16 *rate)
{
    unsigned long t = 0, date, ticks = 0;
    unsigned short day;
    os9_time(3, &t, &date, &day, &ticks);
    u16 r = (u16)(ticks >> 16);
    if (rate)
        *rate = r;
    return (u32)(t & 0x0FFF) * r + (ticks & 0xFFFF);
}

/* Makes the status call of r (I$SetStt if set is 1, else I$GetStt) and
   writes the result registers back to r. Returns 0 or -1. */
static int stt(struct kit_regs *r, int set)
{
    struct os9_regs o = { 0 };
    o.d2 = r->d2;
    o.d3 = r->d3;
    o.d4 = r->d4;
    o.a0 = (void *)r->a0;
    int e = set ? os9_setstt((unsigned short)r->d0, (unsigned short)r->d1, &o)
                : os9_getstt((unsigned short)r->d0, (unsigned short)r->d1, &o);
    if (e)
        return -1;
    r->d0 = o.d0;
    r->d1 = o.d1;
    r->d2 = o.d2;
    r->d3 = o.d3;
    r->d4 = o.d4;
    r->a0 = (u32)o.a0;
    return 0;
}

/* Makes an I$SetStt call with the registers of r. Returns 0 or -1. */
int kit_setstt(struct kit_regs *r) { return stt(r, 1); }

/* Makes an I$GetStt call with the registers of r. Returns 0 or -1. */
int kit_getstt(struct kit_regs *r) { return stt(r, 0); }
