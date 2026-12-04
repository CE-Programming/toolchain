; SPDX-License-Identifier: LGPL-3.0-or-later
; Experimental full-speed root-port iTD primitives. No MMIO here.
; C ABI: 3-byte stack slots, IX/IY callee saved, uint8_t return in A.
; The caller validates all fields, owns the buffers and serializes operations.
; Link edits are only allowed after the periodic schedule is confirmed idle.
;
; void iso_native_prepare(uint8_t *td, const uint8_t *fields)
; fields: DMA offset (3), packet length (2), max packet (2), address,
; endpoint number, flags (bit 0 IN, bit 1 IOC).
; A single transaction in slot 0. Page crossing is excluded by caller.
.global _iso_native_prepare
_iso_native_prepare:
	push ix
	ld ix,0
	add ix,sp
	push iy
	ld hl,(ix+6)
	ld (hl),0
	push hl
	pop de
	inc de
	ld bc,63
	ldir
	ld iy,(ix+6)
	ld hl,(ix+9)
	ld (iy+0),1
	ld a,(hl)
	ld (iy+4),a
	inc hl
	ld a,(hl)
	ld b,a
	and a,15
	ld (iy+5),a
	ld a,b
	and a,0xf0
	ld (iy+37),a
	inc hl
	ld a,(hl)
	ld (iy+38),a
	inc hl
	ld a,(hl)
	ld (iy+6),a
	inc hl
	ld a,(hl)
	and a,15
	or a,0x80
	ld (iy+7),a
	inc hl
	ld a,(hl)
	ld (iy+40),a
	inc hl
	ld a,(hl)
	ld (iy+41),a
	inc hl
	ld a,(hl)
	ld (iy+36),a
	inc hl
	ld a,(hl)
	or a,(iy+37)
	ld (iy+37),a
	inc hl
	bit 0,(hl)
	jr z,.Liso_out
	set 3,(iy+41)
.Liso_out:
	bit 1,(hl)
	jr z,.Liso_no_ioc
	set 7,(iy+5)
.Liso_no_ioc:
	ld (iy+44),1
	pop iy
	pop ix
	ret

; void iso_native_attach(uint8_t *head, uint8_t *td,
;                        unsigned dma, unsigned meta)
; Preserve existing head's low 16-bit typed successor and isolate its
; physical address high bits from the software bandwidth word.
; Only direct-root iTDs allocated in bank D1 are contemplated here.
.global _iso_native_attach
_iso_native_attach:
	push ix
	ld ix,0
	add ix,sp
	ld hl,(ix+6)
	ld de,(ix+9)
	ld bc,2
	ldir
	ld a,(hl)
	and a,7
	ld (de),a
	inc de
	xor a,a
	ld (de),a
	ld hl,(ix+6)
	ld a,(ix+12)
	ld (hl),a
	inc hl
	ld a,(ix+13)
	ld (hl),a
	inc hl
	ld a,(ix+15)
	ld (hl),a
	inc hl
	ld a,(ix+16)
	ld (hl),a
	pop ix
	ret

; void iso_native_detach(uint8_t *head, uint8_t *td, unsigned meta)
; Copy the CURRENT successor: ordinary interrupt topology may have changed.
; Restore the caller-calculated bandwidth word, not a stale saved entry.
.global _iso_native_detach
_iso_native_detach:
	push ix
	ld ix,0
	add ix,sp
	ld hl,(ix+9)
	ld de,(ix+6)
	ld bc,2
	ldir
	ld a,(ix+12)
	ld (de),a
	inc de
	ld a,(ix+13)
	ld (de),a
	pop ix
	ret

; uint8_t iso_native_status(const uint8_t *td)
; Preserve raw status flags; ACTIVE is not a successful completion.
.global _iso_native_status
_iso_native_status:
	pop bc
	pop hl
	push hl
	push bc
	ld de,7
	add hl,de
	ld a,(hl)
	and a,0xf0
	ret

; Decode a link byte for the software walker. All non-QH, nonterminated
; links have their forward link at descriptor byte zero. The driver's
; walking cursor uses descriptor+4, so normalize type bits to 0b100.
; The ordinary QH cursor remains descriptor+2. Do not follow T=1.
; Shared macro used in upstream call sites and the native test harness.

; unsigned iso_native_dma(unsigned cpu, unsigned length)
; Return contiguous RAM DMA offset or 0xffffff on invalid span.
; Does not certify ownership, alignment, or page-boundary suitability.
.global _iso_native_dma
_iso_native_dma:
    push ix
    ld ix,0
    add ix,sp
    ld hl,(ix+6)
    ld de,0xd00000
    or a,a
    sbc hl,de
    jr c,.Ldma_invalid
    push hl
    ld de,0x65800
    ex de,hl
    or a,a
    sbc hl,de
    jr c,.Ldma_pop_invalid
    jr z,.Ldma_pop_invalid
    ld de,(ix+9)
    or a,a
    sbc hl,de
    jr c,.Ldma_pop_invalid
    pop hl
    pop ix
    ret
.Ldma_pop_invalid:
    pop hl
.Ldma_invalid:
    ld hl,0xffffff
    pop ix
    ret
