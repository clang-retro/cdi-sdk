/*
 * sys.c - the clock, memory, files and the check for the MPEG cartridge.
 *
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 the CD-i toolkit's authors
 * Copyright (c) 2026 clang-retro contributors
 */
#include "internal.h"
#include <stdlib.h>

static u16 rate = 100;

/* Returns the system clock in ticks. */
u32 cdi_ticks(void) { return kit_time(&rate); }

/* Returns the number of ticks in a second (100 on most players). */
u32 cdi_tick_rate(void)
{
    if (!rate)
        kit_time(&rate);
    return rate ? rate : 100;
}

/* Sleeps for ticks (1: gives up the time slice). */
void cdi_sleep(u32 ticks) { kit_sleep(ticks); }

/* Stops the program with status. The player goes back to its menu. */
void cdi_exit(int status) { exit(status); }

/* Returns 1 if a Digital Video Cartridge is in the player, else 0. */
int cdi_has_mpeg(void)
{
    static s8 known = -1;
    if (known < 0)
        known = (s8)kit_probe();
    return known;
}

/* Gets size bytes of memory from OS-9. Returns 0 if there is not enough. */
void *mem_alloc(u32 size) { return kit_srqmem((size + 1) & ~1u); }

/* Gives back memory from mem_alloc. size must be the size that you asked for. */
void mem_free(void *p, u32 size)
{
    if (p)
        kit_srtmem(p, (size + 1) & ~1u);
}

/* Reads all of a file into new memory. Writes its size to *size if size is
   not null. Returns 0 if the file cannot be read. */
void *file_load(const char *name, u32 *size)
{
    int path = kit_open(name, 1);
    if (path < 0)
        return 0;
    s32 n = kit_size(path);
    u8 *p = 0;
    if (n > 0 && (p = mem_alloc((u32)n)) != 0) {
        if (kit_read(path, p, (u32)n) != n) {
            mem_free(p, (u32)n);
            p = 0;
        }
    }
    kit_close(path);
    if (p && size)
        *size = (u32)n;
    return p;
}

/* Gives back the memory of a file from file_load. */
void file_free(void *p, u32 size) { mem_free(p, size); }
