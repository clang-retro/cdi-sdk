/*
 * regcall.S - OS-9 calls that take a register block (struct os9_regs).
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 *
 * struct os9_regs has the fields d0, d1, d2, d3, d4, d5, a0, a1, a2 at
 * offsets 0, 4, 8, ... 32. The C calling convention puts the arguments on
 * the stack. d2-d7 and a2-a6 must keep their values for the caller.
 */

	.text

/*
 * REGCALL name, code, fixed
 * Makes a function "int name(unsigned short x, unsigned short fn,
 * struct os9_regs *r)" when fixed is 1: d0 = x and d1 = fn, the other
 * registers come from r. When fixed is 0 the function is
 * "int name(unsigned short fn, struct os9_regs *r)": d1 = fn and the
 * other registers (d0 too) come from r. The function stores the result
 * registers in r and returns 0, or the error code when carry is set.
 */
	.macro	REGCALL name, code, fixed
	.globl	\name
	.type	\name,@function
\name:
	movem.l	%d2-%d5/%a2,-(%sp)	/* 5 registers: 20 bytes */
	.if	\fixed
	move.l	(32,%sp),%a1		/* r */
	movem.l	(8,%a1),%d2-%d5		/* d2-d5 */
	move.l	(32,%a1),%a2
	move.l	(28,%a1),-(%sp)		/* a1, set last */
	move.l	(24,%a1),%a0
	moveq	#0,%d0
	move.w	(26+4,%sp),%d0		/* x */
	moveq	#0,%d1
	move.w	(30+4,%sp),%d1		/* fn */
	.else
	move.l	(28,%sp),%a1		/* r */
	movem.l	(8,%a1),%d2-%d5
	move.l	(32,%a1),%a2
	move.l	(28,%a1),-(%sp)
	move.l	(24,%a1),%a0
	move.l	(0,%a1),%d0
	moveq	#0,%d1
	move.w	(26+4,%sp),%d1		/* fn */
	.endif
	move.l	(%sp)+,%a1
	trap	#0
	.short	\code
	bcs	1f
	move.l	%a1,-(%sp)
	.if	\fixed
	move.l	(32+4,%sp),%a1
	.else
	move.l	(28+4,%sp),%a1
	.endif
	movem.l	%d0-%d5,(0,%a1)
	move.l	%a0,(24,%a1)
	move.l	(%sp)+,(28,%a1)
	move.l	%a2,(32,%a1)
	moveq	#0,%d0
	bra	2f
1:	moveq	#0,%d0
	move.w	%d1,%d0
2:	movem.l	(%sp)+,%d2-%d5/%a2
	rts
	.size	\name,.-\name
	.endm

	REGCALL	os9_getstt, 0x8D, 1
	REGCALL	os9_setstt, 0x8E, 1
	REGCALL	os9_event,  0x53, 0
	REGCALL	os9_alarm,  0x56, 0

	.section .note.GNU-stack,"",@progbits
