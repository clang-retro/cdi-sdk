/*
 * windows.h - the small part of the Win32 API that the OpenGL screen
 * savers of the Win32 SDK use, for the CD-i. The savers compile with
 * it, but the CD-i has no windows and no dialog boxes: the dialog calls
 * do nothing.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * Copyright (c) 2026 clang-retro contributors
 */
#ifndef CDI_SS_WINDOWS_H
#define CDI_SS_WINDOWS_H

#include <stddef.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define WINAPI
#define CALLBACK
#define APIENTRY
#define TRUE 1
#define FALSE 0

typedef int BOOL;
typedef unsigned int UINT;
typedef unsigned long DWORD;
typedef long LONG;
typedef unsigned short WORD;
typedef unsigned char BYTE;
typedef long LPARAM;
typedef unsigned int WPARAM;
typedef long LRESULT;
typedef char TCHAR;
typedef char *LPSTR;
typedef const char *LPCSTR;
typedef void *HANDLE;
typedef void *HWND;
typedef void *HINSTANCE;
typedef void *HMODULE;
typedef void *HDC;
typedef void *HGLRC;

#define LOWORD(l) ((WORD)((DWORD)(l) & 0xFFFF))
#define HIWORD(l) ((WORD)(((DWORD)(l) >> 16) & 0xFFFF))

#define WM_INITDIALOG 0x0110
#define WM_COMMAND 0x0111
#define IDOK 1
#define IDCANCEL 2
#define MB_OK 0
#define CB_ADDSTRING 0x0143
#define CB_GETCURSEL 0x0147
#define CB_RESETCONTENT 0x014B
#define CB_SETCURSEL 0x014E
#define LMEM_FIXED 0
#define LPTR 0x40

/* The instance of the program (there is only one on the CD-i). */
extern HINSTANCE hMainInstance;

/* Gives the instance of the program. */
static inline HINSTANCE GetModuleHandle(LPCSTR name) { (void)name; return hMainInstance; }

/* Gives 0: the CD-i program has no string resources. */
static inline int LoadString(HINSTANCE h, UINT id, LPSTR buf, int n)
{
    (void)h; (void)id;
    if (n > 0)
        buf[0] = 0;
    return 0;
}

/* Does nothing: the CD-i has no message boxes. Gives IDOK. */
static inline int MessageBox(HWND w, LPCSTR text, LPCSTR caption, UINT type)
{
    (void)w; (void)text; (void)caption; (void)type;
    return IDOK;
}

/* Gets n bytes of memory (LPTR: set to 0). Gives NULL if there is not sufficient memory. */
static inline void *LocalAlloc(UINT flags, size_t n)
{
    void *p = malloc(n);
    if (p && (flags & LPTR))
        memset(p, 0, n);
    return p;
}

/* Releases memory from LocalAlloc. Gives NULL. */
static inline void *LocalFree(void *p) { free(p); return NULL; }

/* The dialog box calls. The CD-i has no dialog boxes, so they do nothing. */
static inline HWND GetDlgItem(HWND d, int id) { (void)d; (void)id; return 0; }
/* Does nothing (no dialog boxes). Gives 0. */
static inline LRESULT SendMessage(HWND w, UINT m, WPARAM wp, LPARAM lp) { (void)w; (void)m; (void)wp; (void)lp; return 0; }
/* Does nothing (no dialog boxes). */
static inline BOOL CheckRadioButton(HWND d, int first, int last, int id) { (void)d; (void)first; (void)last; (void)id; return TRUE; }
/* Does nothing (no dialog boxes). */
static inline BOOL CheckDlgButton(HWND d, int id, UINT check) { (void)d; (void)id; (void)check; return TRUE; }
/* Does nothing (no dialog boxes). */
static inline HWND SetFocus(HWND w) { (void)w; return 0; }
/* Does nothing (no dialog boxes). */
static inline BOOL EndDialog(HWND d, int result) { (void)d; (void)result; return TRUE; }
/* Does nothing (no debugger). */
static inline void OutputDebugStringA(LPCSTR s) { (void)s; }
/* Does nothing (no debugger). */
static inline void DebugBreak(void) {}

#endif
