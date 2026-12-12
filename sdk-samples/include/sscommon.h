/*
 * sscommon.h - the common layer of the OpenGL screen savers of the Win32
 * SDK, for the CD-i. sscdi.c has the code. The saver gives its context
 * (ss_Init), and the layer makes a softgl context, calls the saver's
 * functions and shows each frame on the CD-i screen.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * Copyright (c) 2026 clang-retro contributors
 */
#ifndef CDI_SS_SSCOMMON_H
#define CDI_SS_SSCOMMON_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The string resources of the common layer (the CD-i has none). */
#define IDS_INIFILE 1001
#define IDS_ERROR 1002
#define IDS_START_FAILED 1003

/* The kinds of depth buffer. */
#define SS_DEPTH16 1
#define SS_DEPTH32 2

/* Limits x to the range from lo to hi. */
#define SS_CLAMP_TO_RANGE2(x, lo, hi) \
    do { if ((x) < (lo)) (x) = (lo); else if ((x) > (hi)) (x) = (hi); } while (0)

typedef struct { int width, height; } ISIZE;
typedef struct { float x, y; } POINT2D;
typedef struct { POINT2D posInc, posIncVary; } MOTION_INFO;
typedef struct { ISIZE size; MOTION_INFO motionInfo; } CHILD_INFO;

typedef void (*SSINITPROC)(void *data);
typedef void (*SSUPDATEPROC)(void *data);
typedef void (*SSCHILDSIZEPROC)(ISIZE *parent, CHILD_INFO *child);

/* How the floating window (the floater) moves. */
typedef struct {
    BOOL bMotion;                   /* the floater moves on the screen */
    SSCHILDSIZEPROC ChildSizeFunc;  /* gives its size and its speed */
} FLOATER_INFO;

/* What the saver asks for. */
typedef struct {
    BOOL bFloater;                  /* draw in a floater, not on the full screen */
    FLOATER_INFO floaterInfo;
    BOOL bDoubleBuf;
    int depthType;                  /* SS_DEPTH16 or SS_DEPTH32, 0 for none */
    void *data;                     /* given to the init and update functions */
} SSContext;

/* The saver gives these. */
SSContext *ss_Init(void);
BOOL ss_ConfigInit(HWND hDlg);

/* The saver calls these. */
void ss_InitFunc(SSINITPROC f);
void ss_UpdateFunc(SSUPDATEPROC f);
BOOL ss_fOnGL11(void);
BOOL ss_RegistrySetup(HINSTANCE h, int section, int file);
int ss_GetRegistryInt(int name, int def);
void ss_WriteRegistryInt(int name, int value);
void ss_SetupTrackbar(HWND d, int id, int lo, int hi, int step, int page, int pos);
int ss_GetTrackbarPos(HWND d, int id);

#ifdef __cplusplus
}
#endif
#endif
