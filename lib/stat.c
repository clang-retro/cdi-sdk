/*
 * stat.c - helpers for I$GetStt and I$SetStt, and the program module.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <os9.h>

extern char *__os9_module;

/* Makes struct os9_regs r empty. */
static void
clear_regs(struct os9_regs *r)
{
    r->d0 = r->d1 = r->d2 = r->d3 = r->d4 = r->d5 = 0;
    r->a0 = r->a1 = r->a2 = 0;
}

/* Copies the 128 bytes of path options of path to opt. */
int
os9_gs_opt(unsigned short path, void *opt)
{
    struct os9_regs r;
    clear_regs(&r);
    r.a0 = opt;
    return os9_getstt(path, SS_Opt, &r);
}

/* Sets the 128 bytes of path options of path from opt. */
int
os9_ss_opt(unsigned short path, const void *opt)
{
    struct os9_regs r;
    clear_regs(&r);
    r.a0 = (void *)opt;
    return os9_setstt(path, SS_Opt, &r);
}

/* Gets the size of the file open on path. */
int
os9_gs_size(unsigned short path, unsigned long *size)
{
    struct os9_regs r;
    int             err;
    clear_regs(&r);
    err = os9_getstt(path, SS_Size, &r);
    if (!err && size)
        *size = r.d2;
    return err;
}

/* Sets the size of the file open on path. */
int
os9_ss_size(unsigned short path, unsigned long size)
{
    struct os9_regs r;
    clear_regs(&r);
    r.d2 = size;
    return os9_setstt(path, SS_Size, &r);
}

/* Gets the file position of path. */
int
os9_gs_pos(unsigned short path, unsigned long *pos)
{
    struct os9_regs r;
    int             err;
    clear_regs(&r);
    err = os9_getstt(path, SS_Pos, &r);
    if (!err && pos)
        *pos = r.d2;
    return err;
}

/* Returns 0 if path is not at end of file, E_EOF at the end. */
int
os9_gs_eof(unsigned short path)
{
    struct os9_regs r;
    clear_regs(&r);
    return os9_getstt(path, SS_EOF, &r);
}

/* Gets the number of bytes ready to read on an SCF path (0 if none). */
int
os9_gs_ready(unsigned short path, unsigned long *count)
{
    struct os9_regs r;
    int             err;
    clear_regs(&r);
    err = os9_getstt(path, SS_Ready, &r);
    if (err == E_NOTRDY) {
        r.d1 = 0;
        err = 0;
    }
    if (!err && count)
        *count = r.d1;
    return err;
}

/* Copies the device name of path (32 bytes with the NUL) to name. */
int
os9_gs_devnm(unsigned short path, char *name)
{
    struct os9_regs r;
    clear_regs(&r);
    r.a0 = name;
    return os9_getstt(path, SS_DevNm, &r);
}

/* Copies the first size bytes of the file descriptor sector of path. */
int
os9_gs_fd(unsigned short path, unsigned short size, void *fd)
{
    struct os9_regs r;
    clear_regs(&r);
    r.d2 = size;
    r.a0 = fd;
    return os9_getstt(path, SS_FD, &r);
}

/* Sets the attributes of the file open on path. */
int
os9_ss_attr(unsigned short path, unsigned short attributes)
{
    struct os9_regs r;
    clear_regs(&r);
    r.d2 = attributes;
    return os9_setstt(path, SS_Attr, &r);
}

/* Asks for signal sig when data is ready on path. */
int
os9_ss_ssig(unsigned short path, unsigned short sig)
{
    struct os9_regs r;
    clear_regs(&r);
    r.d2 = sig;
    return os9_setstt(path, SS_SSig, &r);
}

/* Cancels an os9_ss_ssig request on path. */
int
os9_ss_relea(unsigned short path)
{
    struct os9_regs r;
    clear_regs(&r);
    return os9_setstt(path, SS_Relea, &r);
}

/* Returns the program module of the process, from its startup registers. */
const struct os9_modhdr *
os9_module(void)
{
    return (const struct os9_modhdr *)__os9_module;
}

/* Returns the name of a module. */
const char *
os9_modname(const struct os9_modhdr *mod)
{
    return (const char *)mod + mod->m_name;
}
