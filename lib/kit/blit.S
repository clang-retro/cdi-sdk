/*
 * blit.S - the inner loops of the drawing functions.
 *
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 the CD-i toolkit's authors
 * Copyright (c) 2026 clang-retro contributors
 *
 * The 68070 is slow, so these loops move 40 or 48 bytes for each movem
 * where they can. The arguments are on the stack (the C calling
 * convention); d0-d1/a0-a1 can change.
 *
 * The LLVM m68k assembler does not know dbra and adda.w, and ";" starts a
 * comment there. The macros below write the instruction words.
 */
#define SW 384			/* the width of the screen */

/* dbra %dR,LABEL ("." in the second word is PC + 2, as dbra needs). */
	.macro	dbra_ r, label
	.short	0x51C8 + \r
	.short	\label - .
	.endm
/* adda.w %dD,%aA */
	.macro	addaw_ d, a
	.short	0xD0C0 | (\a << 9) | \d
	.endm

	.text

/*
 * void cdi_fill(void *dst, u32 bytes, u32 value): writes bytes bytes of
 * value (the same byte 4 times) from dst. dst is even. It writes 48-byte
 * blocks with movem (down from the end), then longs, then bytes.
 */
	.globl	cdi_fill
	.type	cdi_fill,@function
cdi_fill:
	movem.l	%d2-%d7/%a2-%a6,-(%sp)	/* 44 bytes */
	move.l	(48,%sp),%a0
	move.l	(52,%sp),%d0
	move.l	(56,%sp),%d1
	move.l	%d1,%d2
	move.l	%d1,%d3
	move.l	%d1,%d4
	move.l	%d1,%d5
	move.l	%d1,%d6
	move.l	%d1,%d7
	move.l	%d1,%a1
	move.l	%d1,%a2
	move.l	%d1,%a3
	move.l	%d1,%a4
	move.l	%d1,%a5
	lea	(0,%a0,%d0.l),%a6	/* the end: movem fills down from it */
1:	cmpi.l	#48,%d0
	bcs	2f
	movem.l	%d1-%d7/%a1-%a5,-(%a6)
	sub.l	#48,%d0
	bra	1b
2:	sub.l	#4,%d0
	bcs	3f
	move.l	%d1,-(%a6)
	bra	2b
3:	add.l	#4,%d0
	beq	9f
4:	move.b	%d1,-(%a6)
	sub.l	#1,%d0
	bne	4b
9:	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts

/*
 * void cdi_runs(const u8 *src, const u16 *runs, u8 *dst, int h, int srcw):
 * copies the solid runs of an image (from mkgfx.py: u16 skip, u16 length
 * and so on, 0xFFFF at the end of a row) to the screen. The transparent
 * pixels cost nothing.
 */
	.globl	cdi_runs
	.type	cdi_runs,@function
cdi_runs:
	movem.l	%d2-%d4/%a2-%a4,-(%sp)	/* 24 bytes */
	move.l	(28,%sp),%a0		/* the source row */
	move.l	(32,%sp),%a1		/* the runs */
	move.l	(36,%sp),%a2		/* the screen row */
	move.l	(40,%sp),%d3		/* rows */
	move.l	(44,%sp),%d4		/* the source width */
	bra	5f
1:	move.l	%a0,%a3
	move.l	%a2,%a4
2:	move.w	(%a1)+,%d0		/* skip */
	cmpi.w	#-1,%d0
	beq	4f
	addaw_	0, 3			/* adda.w %d0,%a3 */
	addaw_	0, 4			/* adda.w %d0,%a4 */
	move.w	(%a1)+,%d1		/* length */
	sub.w	#1,%d1
3:	move.b	(%a3)+,(%a4)+
	dbra_	1, 3b
	bra	2b
4:	adda.l	%d4,%a0
	lea	(SW,%a2),%a2
5:	sub.l	#1,%d3
	bpl	1b
	movem.l	(%sp)+,%d2-%d4/%a2-%a4
	rts

/*
 * void cdi_copy(const u8 *src, int srcw, u8 *dst, int w, int h): copies a
 * w x h box to the screen. If the two rows start at even addresses, it
 * copies 40-byte blocks with movem, then longs, then bytes; else bytes.
 */
	.globl	cdi_copy
	.type	cdi_copy,@function
cdi_copy:
	movem.l	%d2-%d7/%a2-%a6,-(%sp)	/* 44 bytes */
	move.l	(48,%sp),%a0
	move.l	(56,%sp),%a1
	bra	9f
1:	move.l	%a0,%a2
	move.l	%a1,%a3
	move.l	(60,%sp),%d0		/* w */
	move.l	%a2,%d1
	move.l	%a3,%d2
	or.l	%d2,%d1
	btst	#0,%d1
	bne	6f			/* an odd start: bytes */
	bra	3f
2:	movem.l	(%a2)+,%d1-%d7/%a4-%a6	/* 40 bytes */
	movem.l	%d1-%d7/%a4-%a6,(%a3)
	lea	(40,%a3),%a3
3:	sub.l	#40,%d0
	bcc	2b
	add.l	#40,%d0
	move.w	%d0,%d1
	lsr.w	#2,%d1
	and.w	#3,%d0
	bra	5f
4:	move.l	(%a2)+,(%a3)+
5:	dbra_	1, 4b
	bra	7f
6:	move.b	(%a2)+,(%a3)+
7:	dbra_	0, 6b
	move.l	(52,%sp),%d1		/* the source width */
	adda.l	%d1,%a0
	lea	(SW,%a1),%a1
9:	sub.l	#1,(64,%sp)		/* h */
	bpl	1b
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts

/*
 * void cdi_fill_rect(u8 *dst, int w, int h, u32 value): fills a w x h box
 * of the screen. value is the colour 4 times.
 */
	.globl	cdi_fill_rect
	.type	cdi_fill_rect,@function
cdi_fill_rect:
	movem.l	%d2-%d7/%a2-%a6,-(%sp)	/* 44 bytes */
	move.l	(48,%sp),%a0
	move.l	(60,%sp),%d1
	move.l	%d1,%d2
	move.l	%d1,%d3
	move.l	%d1,%d4
	move.l	%d1,%d5
	move.l	%d1,%d6
	move.l	%d1,%a2
	move.l	%d1,%a3
	move.l	%d1,%a4
	move.l	%d1,%a5
	bra	9f
1:	move.l	%a0,%a1
	move.l	(52,%sp),%d0		/* w */
	move.l	%a1,%d7
	btst	#0,%d7
	beq	2f
	move.b	%d1,(%a1)+		/* to an even address */
	sub.l	#1,%d0
	bra	2f
3:	movem.l	%d1-%d6/%a2-%a5,(%a1)	/* 40 bytes */
	lea	(40,%a1),%a1
2:	sub.l	#40,%d0
	bcc	3b
	add.l	#40,%d0
	move.w	%d0,%d7
	lsr.w	#2,%d7
	and.w	#3,%d0
	bra	5f
4:	move.l	%d1,(%a1)+
5:	dbra_	7, 4b
	bra	7f
6:	move.b	%d1,(%a1)+
7:	dbra_	0, 6b
	lea	(SW,%a0),%a0
9:	sub.l	#1,(56,%sp)		/* h */
	bpl	1b
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts

/*
 * void cdi_trap(u8 *row, int h, s32 xa, s32 da, s32 xb, s32 db, u32 value):
 * fills h rows from row (the start of a row of the screen). In each row
 * it fills the pixels from xa to xb (16.16 values, in any order, both
 * included) cut to the screen, then adds da to xa and db to xb. value
 * has the colour 4 times. h is more than 0. This is the inner loop of
 * gfx_triangle.
 */
	.globl	cdi_trap
	.type	cdi_trap,@function
cdi_trap:
	movem.l	%d2-%d7,-(%sp)		/* 24 bytes */
	move.l	(28,%sp),%a0		/* row */
	move.l	(32,%sp),%d0		/* h */
	move.l	(36,%sp),%d1		/* xa */
	move.l	(40,%sp),%d2		/* da */
	move.l	(44,%sp),%d3		/* xb */
	move.l	(48,%sp),%d4		/* db */
	move.l	(52,%sp),%d5		/* value */
1:	move.l	%d1,%d6			/* the left and the right pixel */
	swap	%d6
	ext.l	%d6
	move.l	%d3,%d7
	swap	%d7
	ext.l	%d7
	cmp.l	%d6,%d7
	bge	2f
	move.l	%d6,%a1			/* (in the other order) */
	move.l	%d7,%d6
	move.l	%a1,%d7
2:	cmpi.l	#0,%d6			/* cut to the screen */
	bge	3f
	moveq	#0,%d6
3:	cmpi.l	#SW-1,%d7
	ble	4f
	move.l	#SW-1,%d7
4:	sub.l	%d6,%d7			/* the pixels, less 1 */
	bmi	9f
	lea	(0,%a0,%d6.l),%a1
	add.l	#1,%d7
	move.l	%a1,%d6
	btst	#0,%d6
	beq	5f
	move.b	%d5,(%a1)+		/* to an even address */
	sub.l	#1,%d7
5:	move.l	%d7,%d6
	lsr.l	#2,%d6
	and.l	#3,%d7
	bra	62f
61:	move.l	%d5,(%a1)+
62:	dbra_	6, 61b
	bra	72f
71:	move.b	%d5,(%a1)+
72:	dbra_	7, 71b
9:	lea	(SW,%a0),%a0
	add.l	%d2,%d1
	add.l	%d4,%d3
	sub.l	#1,%d0
	bne	1b
	movem.l	(%sp)+,%d2-%d7
	rts
