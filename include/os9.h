/*
 * os9.h - OS-9/68K and CD-RTOS (Philips CD-i) system interface.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 *
 * The values come from the OS-9 Technical Manual (version 2.4), and some
 * from the published behavior of OS-9. This header is not a copy of any
 * Microware header: the names have an os9_ or OS9_ prefix, and the E_ and
 * SS_ names use _ for the $ of the OS-9 names (E$EOF is E_EOF).
 */

#ifndef _OS9_H
#define _OS9_H

#include <os9calls.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Error codes: the low word of d1 after a failed call. */
#define E_ILLFNC     64
#define E_FMTERR     65
#define E_NOTNUM     66
#define E_ILLARG     67
#define E_BUSERR     102
#define E_ADRERR     103
#define E_ILLINS     104
#define E_ZERDIV     105
#define E_CHK        106
#define E_TRAPV      107
#define E_VIOLAT     108
#define E_TRACE      109
#define E_1010       110
#define E_1111       111
#define E_FPUNORDC   148
#define E_FPINXACT   149
#define E_FPDIVZER   150
#define E_FPUNDRFL   151
#define E_FPOPRERR   152
#define E_FPOVERFL   153
#define E_FPNOTNUM   154
#define E_PERMIT     164
#define E_DIFFER     165
#define E_STKOVF     166
#define E_EVNTID     167
#define E_EVNF       168
#define E_EVBUSY     169
#define E_EVPARM     170
#define E_DAMAGE     171
#define E_BADREV     172
#define E_PTHLOST    173
#define E_BADPART    174
#define E_HARDWARE   175
#define E_SECTSIZE   176
#define E_PTHFUL     200
#define E_BPNUM      201
#define E_POLL       202
#define E_BMODE      203
#define E_DEVOVF     204
#define E_BMID       205
#define E_DIRFUL     206
#define E_MEMFUL     207
#define E_UNKSVC     208
#define E_MODBSY     209
#define E_BPADDR     210
#define E_EOF        211
#define E_VCTBSY     212
#define E_NES        213
#define E_FNA        214
#define E_BPNAM      215
#define E_PNNF       216
#define E_SLF        217
#define E_CEF        218
#define E_IBA        219
#define E_HANGUP     220
#define E_MNF        221
#define E_NOCLK      222
#define E_DELSP      223
#define E_IPRCID     224
#define E_PARAM      225
#define E_NOCHLD     226
#define E_ITRAP      227
#define E_PRCABT     228
#define E_PRCFUL     229
#define E_IFORKP     230
#define E_KWNMOD     231
#define E_BMCRC      232
#define E_USIGP      233
#define E_NEMOD      234
#define E_BNAM       235
#define E_BMHP       236
#define E_NORAM      237
#define E_DNE        238
#define E_NOTASK     239
#define E_UNIT       240
#define E_SECT       241
#define E_WP         242
#define E_CRC        243
#define E_READ       244
#define E_WRITE      245
#define E_NOTRDY     246
#define E_SEEK       247
#define E_FULL       248
#define E_BTYP       249
#define E_DEVBSY     250
#define E_DIDC       251
#define E_LOCK       252
#define E_SHARE      253
#define E_DEADLK     254
#define E_FORMAT     255

/* I$GetStt and I$SetStt function codes. Codes 128 and up are for drivers. */
#define SS_Opt      0x00 /* path options (128 bytes) */
#define SS_Ready    0x01 /* data ready test (SCF) */
#define SS_Size     0x02 /* file size */
#define SS_Reset    0x03 /* restore the device head */
#define SS_WTrk     0x04 /* write a track (format) */
#define SS_Pos      0x05 /* file position */
#define SS_EOF      0x06 /* end of file test */
#define SS_Link     0x07 /* link to status routines */
#define SS_ULink    0x08 /* unlink status routines */
#define SS_Feed     0x09 /* form feed */
#define SS_Frz      0x0A /* freeze the device information */
#define SS_SPT      0x0B /* set the sectors per track */
#define SS_SQD      0x0C /* sequence down a hard disk */
#define SS_DCmd     0x0D /* direct command to the device */
#define SS_DevNm    0x0E /* device name (32 bytes) */
#define SS_FD       0x0F /* file descriptor sector */
#define SS_Ticks    0x10 /* record lockout wait time */
#define SS_Lock     0x11 /* lock or release a record */
#define SS_DStat    0x12 /* display status */
#define SS_Joy      0x13 /* joystick value */
#define SS_BlkRd    0x14 /* block read */
#define SS_BlkWr    0x15 /* block write */
#define SS_Reten    0x16 /* tape retention cycle */
#define SS_WFM      0x17 /* write a tape file mark */
#define SS_RFM      0x18 /* read past a tape file mark */
#define SS_ELog     0x19 /* error log */
#define SS_SSig     0x1A /* send a signal when data is ready */
#define SS_Relea    0x1B /* release the SS_SSig request */
#define SS_Attr     0x1C /* file attributes */
#define SS_Break    0x1D /* send a break */
#define SS_RsBit    0x1E /* reserve a bit map sector */
#define SS_FDInf    0x20 /* file descriptor information */
#define SS_EnRTS    0x24 /* enable RTS */
#define SS_DsRTS    0x25 /* disable RTS */
#define SS_DCOn     0x26 /* signal on data carrier detect */
#define SS_DCOff    0x27 /* signal on data carrier loss */
#define SS_Skip     0x28 /* skip tape blocks */
#define SS_Mode     0x29 /* RBF access mode */
#define SS_Open     0x2A /* path open notice */
#define SS_Close    0x2B /* path close notice */
#define SS_Path     0x2C /* CDFM: path name of an open path */
#define SS_Play     0x2D /* CDFM: play a CD-i file */
#define SS_HEADER   0x2E /* CDFM: header of the last sector read */
#define SS_Raw      0x2F /* CDFM: read raw sectors */
#define SS_Seek     0x30 /* CDFM: physical seek */
#define SS_Abort    0x31 /* CDFM: abort an asynchronous operation */
#define SS_CDDA     0x32 /* CDFM: play CD digital audio */
#define SS_Pause    0x33 /* CDFM: pause the disc */
#define SS_Eject    0x34 /* CDFM: open the drive door */
#define SS_Mount    0x35 /* CDFM: mount a disc by number */
#define SS_Stop     0x36 /* CDFM: stop the disc */
#define SS_Cont     0x37 /* CDFM: start the disc after a pause */
#define SS_Disable  0x38 /* CDFM: disable the hardware controls */
#define SS_Enable   0x39 /* CDFM: enable the hardware controls */
#define SS_ReadToc  0x3A /* CDFM: read the table of contents */
#define SS_SM       0x3B /* CDFM: sound map control */

/* Access modes (d0.b of I$Open, I$Create, I$Delete, I$ChgDir, F$Load). */
#define OS9_READ       0x01
#define OS9_WRITE      0x02
#define OS9_UPDATE     0x03
#define OS9_EXEC       0x04
#define OS9_INITSIZE   0x20 /* I$Create: d2.l is the initial size */
#define OS9_NOSHARE    0x40
#define OS9_DIR        0x80

/* File attributes (d1.w of I$Create, I$MakDir; FD_ATT). */
#define OS9_ATTR_OREAD   0x01
#define OS9_ATTR_OWRITE  0x02
#define OS9_ATTR_OEXEC   0x04
#define OS9_ATTR_PREAD   0x08
#define OS9_ATTR_PWRITE  0x10
#define OS9_ATTR_PEXEC   0x20
#define OS9_ATTR_NOSHARE 0x40
#define OS9_ATTR_DIR     0x80

/* Device types: the first byte of the path options (PD_DTP). */
#define OS9_DT_SCF  0 /* terminals and other character devices */
#define OS9_DT_RBF  1 /* disks */
#define OS9_DT_PIPE 2 /* pipes */
#define OS9_DT_SBF  3 /* tapes */

/* Signals (F$Send). Codes 32 and up are for programs. */
#define OS9_SIGKILL   0 /* system abort: always kills the process */
#define OS9_SIGWAKE   1 /* wake up */
#define OS9_SIGABORT  2 /* keyboard abort */
#define OS9_SIGINTRPT 3 /* keyboard interrupt */
#define OS9_SIGHANGUP 4 /* modem hangup */

/* F$Time formats. */
#define OS9_TIME_GREGORIAN       0
#define OS9_TIME_JULIAN          1
#define OS9_TIME_GREGORIAN_TICKS 2
#define OS9_TIME_JULIAN_TICKS    3

/* Module types (M$Type), languages (M$Lang) and attributes (M$Attr). */
#define OS9_MT_ANY      0
#define OS9_MT_PROGRAM  1
#define OS9_MT_SUBR     2
#define OS9_MT_MULTI    3
#define OS9_MT_DATA     4
#define OS9_MT_CSDDATA  5
#define OS9_MT_TRAPLIB  11
#define OS9_MT_SYSTEM   12
#define OS9_MT_FILEMAN  13
#define OS9_MT_DRIVER   14
#define OS9_MT_DEVICE   15
#define OS9_ML_ANY      0
#define OS9_ML_OBJECT   1
#define OS9_MA_SYSTEM   0x20
#define OS9_MA_STICKY   0x40
#define OS9_MA_REENT    0x80
#define OS9_MODSYNC     0x4AFC

/*
 * The header of a memory module. The fields after m_parity are in
 * program, trap handler, driver, file manager and system modules.
 */
struct os9_modhdr {
    unsigned short m_id;      /* $4AFC */
    unsigned short m_sysrev;  /* module format revision */
    unsigned long  m_size;    /* size of the module, the CRC included */
    unsigned long  m_owner;   /* group/user ID of the owner */
    unsigned long  m_name;    /* offset of the name */
    unsigned short m_access;  /* access permissions */
    unsigned char  m_type;    /* OS9_MT_... */
    unsigned char  m_lang;    /* OS9_ML_... */
    unsigned char  m_attr;    /* OS9_MA_... */
    unsigned char  m_revs;    /* revision level */
    unsigned short m_edit;    /* edition */
    unsigned long  m_usage;   /* offset of the usage comment */
    unsigned long  m_symbol;  /* symbol table (reserved) */
    unsigned char  m_resvd[14];
    unsigned short m_parity;  /* header parity */
    unsigned long  m_exec;    /* offset of the entry point */
    unsigned long  m_excpt;   /* offset of the default trap entry */
    unsigned long  m_mem;     /* data area size */
    unsigned long  m_stack;   /* stack size */
    unsigned long  m_idata;   /* offset of the initialized data */
    unsigned long  m_irefs;   /* offset of the initialized references */
};

/* The registers of a call: the arguments in, the results out. */
struct os9_regs {
    unsigned long d0, d1, d2, d3, d4, d5;
    void         *a0, *a1, *a2;
};

/*
 * Makes an I$GetStt call with function code fn on path, with the other
 * registers from r, which gets the results. Returns 0 or an error code.
 */
int os9_getstt(unsigned short path, unsigned short fn, struct os9_regs *r);

/*
 * Makes an I$SetStt call with function code fn on path, with the other
 * registers from r, which gets the results. Returns 0 or an error code.
 */
int os9_setstt(unsigned short path, unsigned short fn, struct os9_regs *r);

/* Copies the 128 bytes of path options of path to opt. */
int os9_gs_opt(unsigned short path, void *opt);

/* Sets the 128 bytes of path options of path from opt. */
int os9_ss_opt(unsigned short path, const void *opt);

/* Gets the size of the file open on path. */
int os9_gs_size(unsigned short path, unsigned long *size);

/* Sets the size of the file open on path. */
int os9_ss_size(unsigned short path, unsigned long size);

/* Gets the file position of path. */
int os9_gs_pos(unsigned short path, unsigned long *pos);

/* Returns 0 if path is not at end of file, E_EOF at the end. */
int os9_gs_eof(unsigned short path);

/* Gets the number of bytes ready to read on an SCF path (0 if none). */
int os9_gs_ready(unsigned short path, unsigned long *count);

/* Copies the device name of path (32 bytes with the NUL) to name. */
int os9_gs_devnm(unsigned short path, char *name);

/* Copies the first size bytes of the file descriptor sector of path. */
int os9_gs_fd(unsigned short path, unsigned short size, void *fd);

/* Sets the attributes of the file open on path. */
int os9_ss_attr(unsigned short path, unsigned short attributes);

/* Asks for signal sig when data is ready on path. */
int os9_ss_ssig(unsigned short path, unsigned short sig);

/* Cancels an os9_ss_ssig request on path. */
int os9_ss_relea(unsigned short path);

/*
 * Makes fn the signal intercept routine of the process (F$Icpt): fn gets
 * the signal code. NULL makes signals kill the process again. While fn
 * runs, the program can use its global data.
 */
int os9_intercept(void (*fn)(int sig));

/* Makes an F$Event call with the function code fn and registers r. */
int os9_event(unsigned short fn, struct os9_regs *r);

/* Makes an F$Alarm call with the function code fn and registers r. */
int os9_alarm(unsigned short fn, struct os9_regs *r);

/* Returns the program module of the process, from its startup registers. */
const struct os9_modhdr *os9_module(void);

/* Returns the name of a module. */
const char *os9_modname(const struct os9_modhdr *mod);

#ifdef __cplusplus
}
#endif

#endif /* _OS9_H */
