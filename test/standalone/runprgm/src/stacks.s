	.assume	adl=1

	.set	ti.OP4ToOP1,     0x0202C8
	.set	ti.FindSym,      0x020510
	.set	ti.CreateTStrng, 0x020550
	.set	ti.PopRealO1,    0x0205DC
	.set	ti.PushRealO1,   0x020614
	.set	ti.FixTempCnt,   0x020E80
	.set	ti.PushOper,     0x021010
	.set	ti.PopOper,      0x021014
	.set	ti.OP1,          0xD005F8

	; Keep a live temporary across Input's statement cleanup. The
	; additional 450 * (9 + 1) bytes exceed the entire CPU stack.
	.section .text._fillStacks,"ax",@progbits
	.global	_fillStacks
_fillStacks:
	ld	hl, 1
	call	ti.CreateTStrng
	inc	de
	inc	de
	ld	a, 0x41
	ld	(de), a
	call	ti.OP4ToOP1
	call	ti.PushRealO1
	; Leave #0 live and release #1 and #2. The next temporary
	; would otherwise reuse #1 in the middle of the temp area.
	ld	hl, 1024
	call	ti.CreateTStrng
	ld	hl, 128
	call	ti.CreateTStrng
	ld	de, 1
	call	ti.FixTempCnt
	ld	bc, 450
.L.fill:
	push	bc
	ld	a, c
	call	ti.PushOper
	pop	bc
	push	bc
	ld	(ti.OP1 + 2), bc
	call	ti.PushRealO1
	pop	bc
	dec	bc
	ld	a, b
	or	a, c
	jr	nz, .L.fill
	ret

	.section .text._checkStacks,"ax",@progbits
	.global	_checkStacks
_checkStacks:
	ld	bc, 1
.L.check:
	push	bc
	call	ti.PopOper
	pop	bc
	cp	a, c
	jr	nz, .L.fail
	push	bc
	call	ti.PopRealO1
	pop	bc
	ld	hl, (ti.OP1 + 2)
	or	a, a
	sbc	hl, bc
	jr	nz, .L.fail
	inc	bc
	ld	hl, 451
	or	a, a
	sbc	hl, bc
	jr	nz, .L.check
	call	ti.PopRealO1
	call	ti.FindSym
	jr	c, .L.fail
	inc	de
	inc	de
	ld	a, (de)
	cp	a, 0x41
	jr	nz, .L.fail
	ld	hl, 1
	ret
.L.fail:
	ld	hl, 0
	ret
