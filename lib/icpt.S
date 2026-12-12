/*
 * icpt.S - signal intercept routine (F$Icpt) for C programs.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 *
 * When a signal comes, the kernel saves the registers and calls the
 * intercept routine with d1.w = the signal code and a6 = the value that
 * F$Icpt got in a6. The routine must end with F$RTE, which restores the
 * registers. Here a6 is the data area base of the program, so C code can
 * use its global data.
 */

	.text

/*
 * int os9_intercept(void (*fn)(int sig))
 * Stores fn and installs __os9_icpt_entry, or removes the intercept
 * routine when fn is NULL. Returns 0 or an error code.
 */
	.globl	os9_intercept
	.type	os9_intercept,@function
os9_intercept:
	move.l	(4,%sp),%d0
	move.l	%d0,(__os9_icpt_fn-0x8000,%a6)
	suba.l	%a0,%a0
	cmpi.l	#0,%d0
	beq	1f
	lea	(__os9_icpt_entry,%pc),%a0
1:	trap	#0
	.short	0x09			/* F$Icpt */
	bcs	2f
	moveq	#0,%d0
	rts
2:	moveq	#0,%d0
	move.w	%d1,%d0
	rts
	.size	os9_intercept,.-os9_intercept

/*
 * __os9_icpt_entry
 * The intercept routine: calls fn(sig), then returns with F$RTE.
 */
	.type	__os9_icpt_entry,@function
__os9_icpt_entry:
	moveq	#0,%d0
	move.w	%d1,%d0
	move.l	%d0,-(%sp)
	move.l	(__os9_icpt_fn-0x8000,%a6),%a0
	jsr	(%a0)
	adda.l	#4,%sp
	trap	#0
	.short	0x1E			/* F$RTE */
	.size	__os9_icpt_entry,.-__os9_icpt_entry

	.section .bss.__os9_icpt_fn,"aw",@nobits
	.p2align 1
__os9_icpt_fn:
	.zero	4

	.section .note.GNU-stack,"",@progbits
