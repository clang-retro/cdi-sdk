/*
 * linea.S - the line-A handler and the crash handler of libcdi.
 *
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 the CD-i toolkit's authors
 * Copyright (c) 2026 clang-retro contributors
 *
 * Some parts of the CD-i (the DMA unit of the 68070, at 0x80004000) work
 * only in supervisor mode. The CD-i has no MMU, so a program can write the
 * vector table. kit_install() puts kit_linea at the line-A vector (0x28).
 * An instruction word 0xA00n in the program then calls kit_linea_call(n)
 * in supervisor mode. d0 gets the result; the other registers stay.
 * On the 68070 the stacked PC is at offset 2 of the exception frame.
 *
 * The LLVM m68k assembler does not know all instructions (for example
 * dbra, addq, cmpa and bsr), so this file uses only simple forms.
 */
	.text

/* void kit_install(void): installs the line-A handler and keeps a6. */
	.globl	kit_install
	.type	kit_install,@function
kit_install:
	lea	(kit_linea,%pc),%a0
	move.l	%a0,0x28
	lea	(our_a6,%pc),%a0
	move.l	%a6,(%a0)
	rts

/* The line-A handler. It calls kit_linea_call(word & 0xF). */
kit_linea:
	movem.l	%d1-%d7/%a0-%a6,-(%sp)	/* 56 bytes; SR at 56, PC at 58 */
	move.l	(58,%sp),%a0
	clr.l	%d0
	move.w	(%a0),%d0
	and.l	#15,%d0
	move.l	%d0,-(%sp)
	jsr	(kit_linea_call@PLT,%pc)
	lea	(4,%sp),%sp
	movem.l	(%sp)+,%d1-%d7/%a0-%a6
	add.l	#2,(2,%sp)		/* return after the 0xA00n word */
	rte

/* int kit_linea_N(void): the line-A calls, for C. */
	.globl	kit_linea_0, kit_linea_1, kit_linea_2
kit_linea_0:
	.short	0xA000
	rts
kit_linea_1:
	.short	0xA001
	rts
kit_linea_2:
	.short	0xA002
	rts

/*
 * int kit_bus_probe(volatile void *addr): supervisor mode only. Reads the
 * word at addr with the bus error vector set here for the time of the
 * read. Returns 1 if the read is good, and 0 after a bus error.
 */
	.globl	kit_bus_probe
	.type	kit_bus_probe,@function
kit_bus_probe:
	move.l	(4,%sp),%a0
	move.l	0x8,%d1			/* the old bus error vector */
	lea	(9f,%pc),%a1
	move.l	%a1,0x8
	move.l	%sp,%a1
	move.w	(%a0),%d0
	nop
	moveq	#1,%d0
1:	move.l	%d1,0x8
	rts
9:	move.l	%a1,%sp			/* drop the bus error frame */
	moveq	#0,%d0
	bra	1b

/*
 * void cdi_catch_crashes(void): points the vectors of bus error, address
 * error, illegal instruction, zero divide, CHK, TRAPV and privilege
 * violation at the stubs below. A fault with a PC in this program shows
 * the crash screen (kit_crash_screen). Other faults go to the old vector.
 */
	.globl	cdi_catch_crashes
	.type	cdi_catch_crashes,@function
cdi_catch_crashes:
	move.l	%a2,-(%sp)
	lea	(kit_install,%pc),%a0
	jsr	(%a0)			/* the handler also needs our a6 */
	lea	(old_vec,%pc),%a1
	lea	(stubs,%pc),%a0
	move.l	#0x8,%a2
	moveq	#6,%d0
1:	move.l	(%a2),(%a1)+
	move.l	%a0,(%a2)+
	lea	(8,%a0),%a0
	sub.l	#1,%d0
	bcc	1b
	move.l	(%sp)+,%a2
	rts

/* 8 bytes each: push the type, then go to crash. */
stubs:
	move.l	#0,-(%sp)
	bra	crash
	move.l	#1,-(%sp)
	bra	crash
	move.l	#2,-(%sp)
	bra	crash
	move.l	#3,-(%sp)
	bra	crash
	move.l	#4,-(%sp)
	bra	crash
	move.l	#5,-(%sp)
	bra	crash
	move.l	#6,-(%sp)
	bra	crash

/* The stack: type (4), then the exception frame (SR at 4, PC at 6). */
crash:
	movem.l	%d0-%d1/%a0,-(%sp)	/* 12 bytes: type at 12, PC at 18 */
	move.l	(18,%sp),%d0
.Lbase:	lea	(.Lbase,%pc),%a0	/* the module header: the module can be */
	adda.l	#__os9_module_base-.Lbase,%a0	/* larger than 32K */
	move.l	%a0,%d1
	cmp.l	%d1,%d0
	bcs	2f			/* PC below this module */
	add.l	(4,%a0),%d1		/* m_size: the end of the module */
	cmp.l	%d1,%d0
	bcc	2f			/* PC above this module */
	movem.l	(%sp)+,%d0-%d1/%a0
	move.l	(%sp)+,%d0		/* the type */
	move.l	%sp,%a0			/* the exception frame */
	move.l	(our_a6,%pc),%a6
	move.w	#0x2700,%sr
	lea	(-1024,%sp),%sp		/* a stack below the frame */
	clr.l	%d1
	move.w	(%a0),%d1		/* SR */
	move.l	(2,%a0),-(%sp)		/* PC */
	move.l	%d1,-(%sp)
	move.l	%d0,-(%sp)
	move.w	#0x2000,%sr		/* interrupts on: the display runs */
	jsr	(kit_crash_screen@PLT,%pc)
3:	bra	3b
2:	/* Not ours: continue at the old vector, with the frame as it was. */
	move.l	(12,%sp),%d0		/* the type */
	add.l	%d0,%d0
	add.l	%d0,%d0
	lea	(old_vec,%pc),%a0
	move.l	(0,%a0,%d0.l),%d0
	move.l	%d0,(12,%sp)		/* the old vector replaces the type */
	movem.l	(%sp)+,%d0-%d1/%a0
	rts				/* to the old vector */

our_a6:	.long	0
old_vec: .long	0, 0, 0, 0, 0, 0, 0
