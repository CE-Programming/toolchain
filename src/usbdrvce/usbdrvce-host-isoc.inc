; SPDX-License-Identifier: LGPL-3.0-or-later
; Experimental host ISO path: up to 32 full-speed root-port packets on one
; endpoint, 256-entry frame list, interval 1. No audio-specific code.
; Descriptor belongs to usbdrvce's existing 64/256-aligned pool. Caller buffer
; must remain valid in RAM until callback. Do not schedule from an ISR.
; Guarded live frame-list publication and retirement are unverified on silicon.
; Cancellation pauses the periodic schedule and checks controller idle status.
; Caller must service events frequently; never load this draft on hardware.
; All mutable state belongs to this loaded library instance.
_IsoTd:          .d24 0
_IsoEp:          .d24 0
_IsoHead:        .d24 0
_IsoHandler:     .d24 0
_IsoData:        .d24 0
_IsoLength:      .d24 0
_IsoCost:        .d24 0
_IsoStart:       .d24 0
_IsoTransferred: .d24 0
_IsoFields:      .space 10,0
_IsoSavedPSE:    .db 0
_IsoResult:      .db 0
_IsoLocked:      .db 0
; FIFO, one endpoint at a time. Each entry owns one iTD and caller buffer.
.equ ISO_QUEUE_CAP,32
.equ ISO_RECORD_SIZE,_IsoTransferred-_IsoTd
_IsoQueue: .space ISO_QUEUE_CAP*ISO_RECORD_SIZE,0
_IsoRead: .db 0
_IsoWrite: .db 0
_IsoCount: .db 0
_IsoQueueEp: .d24 0
_IsoLast: .d24 0
_IsoPolling: .db 0
_IsoInCallback: .db 0
_IsoCallbackSerial: .db 0
_IsoWaitSerial: .db 0
_IsoWaitClock: .d24 0
_IsoCancelError: .d24 0
_IsoFault: .db 0
_IsoNow: .d24 0
_IsoServiceClock: .d24 0
_IsoBatchStop: .db 0
_IsoWasPaused: .db 0
 .ifdef ISO_COALESCE_EXPERIMENT
_IsoPollBudget: .db 0
 .endif
.equ ISO_LEAD, 8
.equ ISO_GUARD, 2
.equ ISO_META_BASE, ((~FS_SBP_PER_FRAME << (15-FS_SBP_PER_FRAME_msb)) & 0xffff) | 1

; Check hardware, not just the software role flag. Z = usable host root port.
_IsoConnected:
	ld	a,(ti.mpUsbOtgCsr+2)
	and	a,ti.bmUsbRole >> 16
	ret	nz
	ld	a,(ti.mpUsbPortStsCtrl)
	and	a,ti.bmUsbCurConnSts | ti.bmUsbPortEn | ti.bmUsbOvercurrActive
	cp	a,ti.bmUsbCurConnSts | ti.bmUsbPortEn
	ret

; Poll periodic status with a bounded count. Don't change PSE while a previous
; enable/disable request is outstanding. Leave all async command bits alone.
; Z = controller confirmed idle. NZ = timeout (no descriptor changes allowed).
_IsoPause:
	ld	a,(ti.mpUsbCmd)
	and	a,ti.bmUsbPeriodicSchedEn
	ld	(_IsoSavedPSE),a
	jr	z,_IsoWaitOff
	ld	hl,ti.mpUsbSts+1
	ld	bc,0xffff
_IsoWaitOn.loop:
	bit	ti.bUsbPeriodicSchedSts-8,(hl)
	jr	nz,_IsoPause.disable
	dec	bc
	ld	a,b
	or	a,c
	jr	nz,_IsoWaitOn.loop
	or	a,1
	ret
_IsoPause.disable:
	ld	hl,ti.mpUsbCmd
	res	ti.bUsbPeriodicSchedEn,(hl)
_IsoWaitOff:
	ld	hl,ti.mpUsbSts+1
	ld	bc,0xffff
_IsoWaitOff.loop:
	bit	ti.bUsbPeriodicSchedSts-8,(hl)
	ret	z
	dec	bc
	ld	a,b
	or	a,c
	jr	nz,_IsoWaitOff.loop
	; A timed-out disable must remain disabled. The caller may retry polling,
	; but must not free either descriptor or payload without acknowledgement.
	or	a,1
	ret
_IsoResume:
	ld	a,(_IsoSavedPSE)
	or	a,a
	ret	z
	call	_IsoConnected
	ret	nz
	ld	hl,ti.mpUsbCmd
	set	ti.bUsbPeriodicSchedEn,(hl)
	ret

; Stable FRINDEX sample, converted to an 11-bit millisecond frame number.
_IsoFrame:
	ld	hl,ti.mpUsbFrameIdx
_IsoFrame.read:
	ld	de,(hl)
	ld	a,(hl)
	cp	a,e
	jr	nz,_IsoFrame.read
	ld	hl,0
	ld	h,d
	ld	l,e
	.rept 3
		srl	h
		rr	l
	.endr
	ld	a,h
	and	a,7
	ld	h,a
	ret

; usb_ScheduleTransfer host iso dispatch; IX = public stack frame,
; IY = endpoint, BC = length, DE = RAM buffer. All returns use existing frame.
_IsoSchedule:
	ld	a,(_IsoFault)
	or	a,a
	jp	nz,_Error.SYSTEM
	ld	a,(_IsoLocked)
	or	a,a
	jp	nz,_Error.SCHEDULE_FULL
	ld	a,(_IsoCount)
	cp	a,ISO_QUEUE_CAP
	jp	nc,_Error.SCHEDULE_FULL
	or	a,a
	jr	z,_IsoSchedule.empty
	push	de
	lea	de,iy+0
	ld	hl,(_IsoQueueEp)
	or	a,a
	sbc	hl,de
	pop	de
	jp	nz,_Error.SCHEDULE_FULL
_IsoSchedule.empty:
	bit_mask	endpoint.flags.hostIso,(iy + (endpoint.flags - endpoint))
	jp	z,_Error.NOT_SUPPORTED
	ld	a,(iy + (endpoint.interval - endpoint))
	cp	a,1
	jp	nz,_Error.NOT_SUPPORTED
 .ifndef ISO_HOST_IN_EXPERIMENT
	bit_mask	endpoint.transferInfo.dir,(iy + (endpoint.transferInfo - endpoint))
	jp	nz,_Error.NOT_SUPPORTED
 .endif
	bit	endpoint_info_eps_lsb,(iy + (endpoint.info - endpoint))
	jp	nz,_Error.NOT_SUPPORTED
	ld	a,(ti.mpUsbCmd)
	and	a,ti.bmUsbFrameListSize | ti.bmUsbRunStop
	cp	a,(2 << ti.bUsbFrameListSize) | ti.bmUsbRunStop
	jp	nz,_Error.NOT_SUPPORTED
	push	bc
	push	de
	push	iy
	call	_IsoConnected
	pop	iy
	pop	de
	pop	bc
	jp	nz,_Error.NO_DEVICE
	; Blocking usb_Transfer's implicit retry protocol is not yet supported.
	push	bc
	push	de
	ld	hl,(ix+15)
	ld	de,usb_Transfer.callback
	or	a,a
	sbc	hl,de
	pop	de
	pop	bc
	jp	z,_Error.NOT_SUPPORTED
	push	de
	push	bc
	ld	hl,(iy + (endpoint.device - endpoint))
	push	hl
	pop	de
	ld	hl,device.hub
	add	hl,de
	ld	hl,(hl)
	ld	de,rootHub
	or	a,a
	sbc	hl,de
	pop	bc
	pop	de
	jp	nz,_Error.NOT_SUPPORTED
	; Requested packet size is bounded by the full-speed endpoint MPS.
	ld	hl,0
	ld	l,(iy + (endpoint.maxPktLen - endpoint))
	ld	a,(iy + (endpoint.maxPktLen+1 - endpoint))
	and	a,7
	ld	h,a
	cp	a,4
	jp	nc,_Error.INVALID_PARAM
	or	a,l
	jp	z,_Error.INVALID_PARAM
	or	a,a
	sbc	hl,bc
	jp	c,_Error.INVALID_PARAM
	add	hl,bc
	ld	(_IsoLength),bc
	ld	(_IsoFields+3),bc
	ld	(_IsoFields+5),hl ; low 16 bits MPS, third byte overwritten below
	ld	a,(iy + (endpoint.addr - endpoint))
	and	a,127
	jp	z,_Error.INVALID_PARAM
	ld	(_IsoFields+7),a
	ld	a,(iy + (endpoint.info - endpoint))
	and	a,15
	jp	z,_Error.INVALID_PARAM
	ld	(_IsoFields+8),a
	ld	a,2 ; IOC, direction from endpoint
	bit_mask	endpoint.transferInfo.dir,(iy + (endpoint.transferInfo - endpoint))
	jr	z,_IsoSchedule.direction
	inc	a
_IsoSchedule.direction:
	ld	(_IsoFields+9),a
	; DMA address validation. The primitive checks full span within RAM.
	push	bc
	push	de
	call	_iso_native_dma
	pop	de
	pop	bc
	push	hl
	ld	de,0xffffff
	or	a,a
	sbc	hl,de
	pop	hl
	jp	z,_Error.INVALID_PARAM
	ld	(_IsoFields),hl
	; Single-page payload restriction for this first native path.
	ld	de,0
	ld	e,l
	ld	a,h
	and	a,15
	ld	d,a
	ld	hl,0x1000
	or	a,a
	sbc	hl,de
	or	a,a
	sbc	hl,bc
	jp	c,_Error.INVALID_PARAM
	; Reserve max-packet bandwidth, in the driver's stuffed-bit-pair encoding.
	ld	hl,0
	ld	a,(_IsoFields+5)
	ld	l,a
	ld	a,(_IsoFields+6)
	ld	h,a
	add	hl,hl
	add	hl,hl
	ld	de,39
	ld	a,(_IsoFields+9)
	bit	0,a
	jr	z,_IsoSchedule.cost
	ld	e,44
_IsoSchedule.cost:
	add	hl,de
	.rept 15-FS_SBP_PER_FRAME_msb
		add	hl,hl
	.endr
	ld	(_IsoCost),hl
	ld	hl,(ix+6)
	ld	(_IsoEp),hl
	ld	hl,(ix+15)
	ld	(_IsoHandler),hl
	ld	hl,(ix+18)
	ld	(_IsoData),hl
	call	_Alloc64Align256
	jp	nz,_Error.NO_MEMORY
	; Only bank D1 is representable by the existing software link walkers.
	push	hl
	ld	de,0xd10000
	or	a,a
	sbc	hl,de
	ld	de,0x10000
	or	a,a
	sbc	hl,de
	pop	hl
	jp	nc,_IsoSchedule.freeUnsupported
	ld	(_IsoTd),hl
	ld	de,_IsoFields
	push	de
	push	hl
	call	_iso_native_prepare
	pop	bc
	pop	bc
 .ifdef ISO_QUIESCENT_EXPERIMENT
	call	_IsoPause
	jp	nz,_IsoSchedule.freeTimeout
 .endif
	; EXPERIMENT: edit only a future frame outside the guard window.
	; Controller prefetch/DMA race behavior still needs physical validation.
	call	_IsoFrame
	ld	(_IsoNow),hl
	ld	a,(_IsoCount)
	or	a,a
	jr	z,_IsoSchedule.freshFrame
	ld	hl,(_IsoLast)
	inc	hl
	ld	de,(_IsoNow)
	or	a,a
	sbc	hl,de
	ld	de,0
	ld	e,l
	ld	a,h
	and	a,7
	ld	d,a
	ex	de,hl
	ld	de,ISO_GUARD+1
	or	a,a
	sbc	hl,de
	jr	c,_IsoSchedule.freshFrame
	ld	de,64
	or	a,a
	sbc	hl,de
	jr	nc,_IsoSchedule.freshFrame
	ld	hl,(_IsoLast)
	inc	hl
	jr	_IsoSchedule.target
_IsoSchedule.freshFrame:
	ld	hl,(_IsoNow)
	ld	de,ISO_LEAD
	add	hl,de
_IsoSchedule.target:
	ld	a,h
	and	a,7
	ld	h,a
	ld	(_IsoStart),hl
	ld	a,l
	ld	hl,0
	ld	l,a
	add	hl,hl
	add	hl,hl
	ld	de,periodicList
	add	hl,de
	ld	(_IsoHead),hl
	push	hl
	pop	iy
	; Accept only a terminated or ordinary QH successor. No mixed iTD chains.
	ld	a,(iy+0)
	bit	0,a
	jr	nz,_IsoSchedule.checkBudget
	and	a,31
	cp	a,2
	jr	nz,_IsoSchedule.freeFull
_IsoSchedule.checkBudget:
	ld	hl,0
	ld	l,(iy+2)
	ld	h,(iy+3)
	ld	a,l
	and	a,7
	cp	a,1
	jr	nz,_IsoSchedule.freeFull
	ld	de,ISO_META_BASE
	or	a,a
	sbc	hl,de
	jr	c,_IsoSchedule.freeFull
	add	hl,de
	ld	de,(_IsoCost)
	add.s hl,de
	jr	c,_IsoSchedule.freeFull
	push	hl ; updated metadata
	ld	hl,(_IsoTd)
	push	hl
	pop	de
	ld	bc,0xd00000
	or	a,a
	sbc	hl,bc
	push	hl ; DMA address
	push	de ; descriptor CPU address
	ld	hl,(_IsoHead)
	push	hl
	call	_iso_native_attach
	pop	bc
	pop	bc
	pop	bc
	pop	bc
 .ifdef ISO_COALESCE_EXPERIMENT
	call	_IsoCoalesceTail
 .endif
	call	_IsoQueuePush
	ld	hl,ti.mpUsbCmd
	set	ti.bUsbPeriodicSchedEn,(hl)
	jp	_Error.success
_IsoSchedule.freeFull:
 .ifdef ISO_QUIESCENT_EXPERIMENT
	call	_IsoResume
 .endif
	call	_IsoFreeTd
	jp	_Error.SCHEDULE_FULL
_IsoSchedule.freeTimeout:
	; The new descriptor was never published. Existing queue stays owned.
	call	_IsoFreeTd
	call	_IsoTimeout
	jp	_Error.TIMEOUT
_IsoSchedule.freeUnsupported:
	call	_Free64Align256
	jp	_Error.NOT_SUPPORTED
_IsoFreeTd:
	ld	hl,(_IsoTd)
	call	_Free64Align256
	ld	hl,0
	ld	(_IsoTd),hl
	ret

; Normal retirement uses the sampled frame guard; forced cancellation requires
; a real controller idle acknowledgement. Both approaches are experimental.
; A = forced callback status (0 means decode actual status). Return HL error
; and NZ on timeout/inconsistent link, leaving ownership intact. On success
; the callback fields and final status remain valid until _IsoNotify.
_IsoUnlink:
	ld	(_IsoResult),a
	ld	c,a
	xor	a,a
	ld	(_IsoWasPaused),a
	ld	a,c
	or	a,a
 .ifndef ISO_QUIESCENT_EXPERIMENT
	jr	z,_IsoUnlink.safe ; normal retirement: guard window checked by _IsoPoll
 .endif
	ld	a,(_IsoBatchStop)
	or	a,a
	jr	nz,_IsoUnlink.safe
	call	_IsoPause
	jp	nz,_IsoTimeout
	ld	a,1
	ld	(_IsoWasPaused),a
_IsoUnlink.safe:
	ld	iy,(_IsoHead)
	ld	hl,(_IsoTd)
	ld	a,l
	cp	a,(iy+0)
	jp	nz,_IsoUnlink.bad
	ld	a,h
	cp	a,(iy+1)
	jp	nz,_IsoUnlink.bad
	ld	hl,0
	ld	l,(iy+2)
	ld	h,(iy+3)
	ld	de,(_IsoCost)
	or	a,a
	sbc	hl,de
	jp	c,_IsoUnlink.bad
	ld	a,l
	and	a,7
	cp	a,1
	jp	nz,_IsoUnlink.bad
	ld	de,ISO_META_BASE
	or	a,a
	sbc	hl,de
	jp	c,_IsoUnlink.bad
	add	hl,de
	push	hl ; updated bandwidth word
	ld	iy,(_IsoTd)
	ld	hl,0
	ld	(_IsoTransferred),hl
	; The controller may have finished a packet before a cancellation stop.
	; Only an ACTIVE transaction receives the forced cancellation status.
	bit	7,(iy+7)
	jr	z,_IsoUnlink.decode
	ld	a,(_IsoResult)
	or	a,a
	jr	nz,_IsoUnlink.restore
_IsoUnlink.decode:
	xor	a,a
	ld	(_IsoResult),a
	ld	a,(iy+7)
	and	a,0xf0
	jr	z,_IsoUnlink.completed
	ld	c,USB_TRANSFER_FAILED
	bit	7,a
	jr	z,_IsoUnlink.notMissed
	set	2,c ; host missed deadline
_IsoUnlink.notMissed:
	bit	6,a
	jr	z,_IsoUnlink.notBuffer
	set	5,c ; DMA/buffer error
_IsoUnlink.notBuffer:
	bit	5,a
	jr	z,_IsoUnlink.notBabble
	set	4,c
_IsoUnlink.notBabble:
	bit	4,a
	jr	z,_IsoUnlink.flags
	set	3,c
_IsoUnlink.flags:
	ld	a,c
	ld	(_IsoResult),a
	jr	_IsoUnlink.restore
_IsoUnlink.completed:
	; For IN the iTD length field is actual bytes received, not residual.
	; Validate it against the original length before reporting success.
	ld	hl,(_IsoEp)
	ld	de,endpoint.transferInfo-endpoint
	add	hl,de
	bit	7,(hl)
	jr	z,_IsoUnlink.outLength
	ld	hl,0
	ld	l,(iy+6)
	ld	a,(iy+7)
	and	a,15
	ld	h,a
	ld	de,(_IsoLength)
	or	a,a
	sbc	hl,de
	jr	z,_IsoUnlink.inLength
	jr	c,_IsoUnlink.inLength
	ld	a,USB_TRANSFER_FAILED | USB_TRANSFER_OVERFLOW
	ld	(_IsoResult),a
	jr	_IsoUnlink.restore
_IsoUnlink.inLength:
 .ifdef ISO_IN_RESIDUAL_EMULATOR
	; Diagnostic ONLY: CEmu appears to write a residual count, contrary
	; to EHCI iTD IN semantics. Never use on physical hardware.
	or	a,a
	sbc	hl,hl ; HL = 0; compute requested length - descriptor count
	ld	h,(iy+7)
	ld	a,h
	and	a,15
	ld	h,a
	ld	l,(iy+6)
	ex	de,hl
	or	a,a
	sbc	hl,de
 .else
	add	hl,de
 .endif
	jr	_IsoUnlink.length
_IsoUnlink.outLength:
	ld	hl,(_IsoLength)
_IsoUnlink.length:
	ld	(_IsoTransferred),hl
_IsoUnlink.restore:
	push	iy
	ld	hl,(_IsoHead)
	push	hl
	call	_iso_native_detach
	pop	bc
	pop	bc
	pop	bc
	call	_IsoFreeTd
	ld	a,(_IsoWasPaused)
	or	a,a
	call	nz,_IsoResume
	ld	hl,0
	xor	a,a
	ret
_IsoUnlink.bad:
	; Do not resume or reclaim anything after a link mismatch.
	ld	a,1
	ld	(_IsoFault),a
	ld	hl,ti.mpUsbCmd
	res	ti.bUsbPeriodicSchedEn,(hl)
	ld	hl,USB_ERROR_SYSTEM
	or	a,1
	ret
_IsoTimeout:
	ld	a,1
	ld	(_IsoFault),a
	ld	hl,USB_ERROR_TIMEOUT
	or	a,1
	ret

; Deliver the existing callback signature. USB_IGNORE cannot retry an expired
; isochronous frame. The application can explicitly schedule a new packet.
_IsoNotify:
	ld	hl,(_IsoData)
	push	hl
	ld	hl,(_IsoTransferred)
	push	hl
	ld	hl,0
	ld	a,(_IsoResult)
	ld	l,a
	push	hl
	ld	hl,(_IsoEp)
	push	hl
	ld	hl,_IsoCallbackSerial
	inc	(hl)
	ld	a,1
	ld	(_IsoInCallback),a
	ld	hl,(_IsoHandler)
	call	_DispatchEvent.dispatch
	xor	a,a
	ld	(_IsoInCallback),a
	pop	bc
	pop	bc
	pop	bc
	pop	bc
	ld	de,USB_IGNORE
	or	a,a
	sbc	hl,de
	jr	nz,_IsoNotify.notIgnore
	ld	hl,USB_ERROR_NOT_SUPPORTED
	jr	_IsoNotify.return
_IsoNotify.notIgnore:
	add	hl,de
_IsoNotify.return:
	ld	de,0
	or	a,a
	sbc	hl,de
	ret

; Service from public polling/event paths. Wait for guard frames before
; unlinking even if ACTIVE already cleared. Non-ISO callbacks remain upstream.
; IOC remains set on the newest descriptor and on every fourth request.
; Clear the previous tail only if it is safely ahead of the sampled frame.
; This reduces periodic IRQ scans without removing the tail wakeup.
 .ifdef ISO_COALESCE_EXPERIMENT
_IsoCoalesceTail:
	ld	a,(_IsoCount)
	or	a,a
	ret	z
	ld	a,(_IsoWrite)
	and	a,3
	ret	z
	call	_IsoFrame
	ex	de,hl
	ld	hl,(_IsoLast)
	or	a,a
	sbc	hl,de
	ld	de,0
	ld	e,l
	ld	a,h
	and	a,7
	ld	d,a
	ex	de,hl
	ld	de,ISO_GUARD+2
	or	a,a
	sbc	hl,de
	ret	c
	ld	de,64
	or	a,a
	sbc	hl,de
	ret	nc
	ld	a,(_IsoWrite)
	dec	a
	and	a,ISO_QUEUE_CAP-1
	call	_IsoQueueAddress
	ld	hl,(hl)
	ld	de,5
	add	hl,de
	res	7,(hl)
	ret
 .endif
_IsoQueueAddress:
	ld	bc,0
	ld	b,a
	ld	c,ISO_RECORD_SIZE
	mlt	bc
	ld	hl,_IsoQueue
	add	hl,bc
	ret
_IsoQueuePush:
    ld a,(_IsoCount)
    or a,a
    jr nz,_IsoQueuePush.store
    call usb_GetCounter
    ld (_IsoServiceClock),hl
_IsoQueuePush.store:
    ld a,(_IsoWrite)
    call _IsoQueueAddress
    ex de,hl
    ld hl,_IsoTd
    ld bc,ISO_RECORD_SIZE
    ldir
    ld hl,(_IsoEp)
    ld (_IsoQueueEp),hl
    ld hl,(_IsoStart)
    ld (_IsoLast),hl
    ld a,(_IsoWrite)
    inc a
    and a,ISO_QUEUE_CAP-1
    ld (_IsoWrite),a
    ld hl,_IsoCount
    inc (hl)
    ret
_IsoQueueLoad:
	ld	a,(_IsoRead)
	call	_IsoQueueAddress
	ld	de,_IsoTd
	ld	bc,ISO_RECORD_SIZE
	ldir
	ret
_IsoQueuePop:
	ld	a,(_IsoRead)
	inc	a
	and	a,ISO_QUEUE_CAP-1
	ld	(_IsoRead),a
	ld	hl,_IsoCount
	dec	(hl)
	ret

; A final ISO completion IRQ may precede the retirement guard. Poll while
; the ISO FIFO is nonempty rather than waiting for another interrupt.
_IsoWaitEvent:
	push	iy
	call	usb_GetCounter
	ld	(_IsoWaitClock),hl
	pop	iy
	ld	a,(_IsoCallbackSerial)
	ld	(_IsoWaitSerial),a
_IsoWaitEvent.loop:
	call	usb_HandleEvents
	ld	de,0
	or	a,a
	sbc	hl,de
	ret	nz
	ld	a,(_IsoCallbackSerial)
	ld	hl,_IsoWaitSerial
	cp	a,(hl)
	jr	nz,_IsoWaitEvent.done
	ld	a,(_IsoCount)
	or	a,a
	jr	z,_IsoWaitEvent.done
	push	iy
	call	usb_GetCounter
	pop	iy
	ld	de,(_IsoWaitClock)
	or	a,a
	sbc	hl,de
	ld	de,24000
	or	a,a
	sbc	hl,de
	jr	c,_IsoWaitEvent.loop
	jp	_IsoCheckAge.timeout
_IsoWaitEvent.done:
	ld	hl,0
	xor	a,a
	ret

_IsoPoll:
	ld	a,(_IsoPolling)
	or	a,a
	jp	nz,_IsoPoll.none
	ld	a,(_IsoLocked)
	or	a,a
	jp	nz,_IsoPoll.none
	push	ix
	push	iy
	ld	a,1
	ld	(_IsoPolling),a
 .ifdef ISO_COALESCE_EXPERIMENT
	ld	a,ISO_QUEUE_CAP
	ld	(_IsoPollBudget),a
 .endif
	call	_IsoCheckAge
	jr	nz,_IsoPoll.exit
	call	_IsoPoll.inner
_IsoPoll.exit:
	push	af
	xor	a,a
	ld	(_IsoPolling),a
	pop	af
	pop	iy
	pop	ix
	ret
; A late service can alias a periodic-list slot. Stop, mark outstanding
; requests and return an error rather than interpreting the modulo frame alone.
; This detects starvation on return to the driver, not while the app is away.
_IsoCheckAge:
    ld a,(_IsoCount)
    or a,a
    ret z
    call usb_GetCounter
    ld de,(_IsoServiceClock)
    ld (_IsoServiceClock),hl
    or a,a
    sbc hl,de
    ld de,24000 ; 128 ms at 48 MHz / 256
    or a,a
    sbc hl,de
    jr c,_IsoCheckAge.ok
_IsoCheckAge.timeout:
    ld a,1
    ld (_IsoFault),a
    ld hl,ti.mpUsbCmd
    res ti.bUsbPeriodicSchedEn,(hl)
    ld hl,USB_ERROR_TIMEOUT
    or a,1
    ret
_IsoCheckAge.ok:
    xor a,a
    ret
_IsoPoll.inner:
	ld	a,(_IsoFault)
	or	a,a
	jr	z,_IsoPoll.checkQueue
	ld	hl,USB_ERROR_SYSTEM
	ret
_IsoPoll.checkQueue:
	ld	a,(_IsoCount)
	or	a,a
	jr	z,_IsoPoll.none
	call	_IsoQueueLoad
	call	_IsoConnected
	jr	nz,_IsoPoll.detached
	call	_IsoFrame
	ld	de,(_IsoStart)
	or	a,a
	sbc	hl,de
	ld	de,0
	ld	e,l
	ld	a,h
	and	a,7
	ld	d,a
	ex	de,hl
	bit	2,h ; negative (future) within 1024-frame window
	jr	nz,_IsoPoll.none
	ld	de,ISO_GUARD
	or	a,a
	sbc	hl,de
	jr	c,_IsoPoll.none
	ld	iy,(_IsoTd)
	bit	7,(iy+7)
	jr	z,_IsoPoll.completed
	ld	a,USB_TRANSFER_FAILED | USB_TRANSFER_HOST_ERROR
	jr	_IsoPoll.retire
_IsoPoll.completed:
	xor	a,a
	jr	_IsoPoll.retire
_IsoPoll.detached:
	ld	a,USB_TRANSFER_CANCELLED | USB_TRANSFER_NO_DEVICE
_IsoPoll.retire:
	call	_IsoUnlink
	ret	nz
	call	_IsoQueuePop
 .ifdef ISO_COALESCE_EXPERIMENT
	call	_IsoNotify
	ret	nz
	ld	hl,_IsoPollBudget
	dec	(hl)
	jr	nz,_IsoPoll.inner
	jr	_IsoPoll.none
 .else
	jp	_IsoNotify
 .endif
_IsoPoll.none:
	ld	hl,0
	xor	a,a
	ret

; Cancel the whole FIFO before removing its endpoint mapping. No client
; callback can enqueue during cancellation, or recursively change interface.
_IsoCleanupEndpoint:
	ld	a,(_IsoCount)
	or	a,a
	jr	z,_IsoCleanupEndpoint.idle
	ld	hl,(_IsoQueueEp)
	lea	de,ix+0
	or	a,a
	sbc	hl,de
	jr	nz,_IsoCleanupEndpoint.idle
	ld	a,1
	ld	(_IsoLocked),a
	call	_IsoPause
	jr	nz,_IsoCleanupEndpoint.pauseError
	ld	a,1
	ld	(_IsoBatchStop),a
	ld	hl,0
	ld	(_IsoCancelError),hl
_IsoCleanupEndpoint.cancel:
	call	_IsoQueueLoad
	ld	a,USB_TRANSFER_CANCELLED | USB_TRANSFER_NO_DEVICE
	call	_IsoUnlink
	jr	nz,_IsoCleanupEndpoint.cancelError
	call	_IsoQueuePop
	call	_IsoNotify
	jr	z,_IsoCleanupEndpoint.next
	ex	de,hl
	ld	hl,(_IsoCancelError)
	ld	bc,0
	or	a,a
	sbc	hl,bc
	jr	nz,_IsoCleanupEndpoint.next
	ld	(_IsoCancelError),de
_IsoCleanupEndpoint.next:
	ld	a,(_IsoCount)
	or	a,a
	jr	nz,_IsoCleanupEndpoint.cancel
	xor	a,a
	ld	(_IsoBatchStop),a
	ld	(_IsoLocked),a
	call	_IsoResume
	ld	hl,(_IsoCancelError)
	ld	de,0
	or	a,a
	sbc	hl,de
	jp	nz,_CleanupEndpoint.popreturn
_IsoCleanupEndpoint.idle:
	pop	de
	push	de
	ld	a,-1
	ld	(de),a
	ld	hl,0
_IsoCleanupEndpoint.free:
	push	hl
	ld	hl,(ix + (endpoint.last - endpoint))
	call	_Free32Align32
	lea	hl,ix + (endpoint.base - endpoint)
	call	_Free64Align256
	pop	hl
	ld	de,0
	or	a,a
	sbc	hl,de
	jp	_CleanupEndpoint.popreturn
_IsoCleanupEndpoint.pauseError:
	call	_IsoTimeout
_IsoCleanupEndpoint.cancelError:
	push	af
	xor	a,a
	ld	(_IsoBatchStop),a
	ld	(_IsoLocked),a
	pop	af
	jp	_CleanupEndpoint.popreturn

_IsoDropForReset:
	ld	a,(_IsoLocked)
	or	a,a
	jr	nz,_IsoDropForReset.busy
	ld	a,(_IsoPolling)
	or	a,a
	jr	nz,_IsoDropForReset.busy
	ld	a,(_IsoFault)
	or	a,a
	jr	nz,_IsoDropForReset.stopHost
	ld	a,(_IsoCount)
	or	a,a
	jr	z,_IsoDropForReset.success
_IsoDropForReset.stopHost:
	; Init/Cleanup invalidate the entire USB allocator. Halt both schedules
	; before that happens; no need to trust or traverse possibly damaged links.
	; Do not reclaim anything if the controller fails to acknowledge halt.
	ld	hl,ti.mpUsbCmd
	ld	a,(hl)
	and	a,~(ti.bmUsbPeriodicSchedEn | ti.bmUsbAsyncSchedEn | ti.bmUsbRunStop)
	ld	(hl),a
	ld	hl,ti.mpUsbSts+1
	ld	bc,0xffff
_IsoDropForReset.waitHalt:
	ld	a,(hl)
	and	a,(ti.bmUsbHcHalted | ti.bmUsbPeriodicSchedSts | ti.bmUsbAsyncSchedSts) >> 8
	cp	a,ti.bmUsbHcHalted >> 8
	jr	z,_IsoDropForReset.success
	dec	bc
	ld	a,b
	or	a,c
	jr	nz,_IsoDropForReset.waitHalt
	jp	_IsoTimeout
_IsoDropForReset.success:
	xor	a,a
	ld	(_IsoRead),a
	ld	(_IsoWrite),a
	ld	(_IsoCount),a
	ld	(_IsoBatchStop),a
	ld	(_IsoFault),a
	ld	hl,0
	ret
_IsoDropForReset.busy:
	ld	hl,USB_ERROR_FAILED
	or	a,1
	ret

; Remove ISO endpoints belonging to the interface before the control request.
; The existing parser is not transactional; this only handles ISO lifetime.
_IsoInterface: .db 0
_IsoChangeAll: .db 0
_IsoChangeInterface: .db 0
_IsoBeforeInterface:
	ld	a,(_IsoLocked)
	or	a,a
	jp	nz,_IsoDropForReset.busy
	ld	a,0
	ld	(_IsoChangeAll),a
	jr	_IsoBeforeChange
_IsoBeforeConfiguration:
	ld	a,(_IsoLocked)
	or	a,a
	jp	nz,_IsoDropForReset.busy
	ld	a,1
	ld	(_IsoChangeAll),a
_IsoBeforeChange:
	ld	a,(_IsoInCallback)
	or	a,a
	jp	nz,_IsoDropForReset.busy
	ld	a,(_IsoLocked)
	or	a,a
	jr	z,_IsoBeforeChange.unlocked
	ld	hl,USB_ERROR_FAILED
	ret
_IsoBeforeChange.unlocked:
	ld	a,(currentRole)
	and	a,ti.bmUsbRole >> 16
	jp	nz,_IsoBeforeChange.ok
	push	iy
	ld	iy,(ix+9)
	ld	hl,(ix+12)
	ld	de,9
	or	a,a
	sbc	hl,de
	jp	c,_IsoBeforeChange.invalid
	ld	a,(iy+0)
	cp	a,9
	jp	c,_IsoBeforeChange.invalid
	ld	a,(_IsoChangeAll)
	or	a,a
	jr	nz,_IsoBeforeChange.config
	ld	a,(iy+1)
	cp	a,INTERFACE_DESCRIPTOR
	jp	nz,_IsoBeforeChange.invalid
	ld	a,(iy+interfaceDescriptor.bInterfaceNumber)
	ld	(_IsoChangeInterface),a
	jr	_IsoBeforeChange.device
_IsoBeforeChange.config:
	ld	a,(iy+1)
	cp	a,CONFIGURATION_DESCRIPTOR
	jr	nz,_IsoBeforeChange.invalid
_IsoBeforeChange.device:
	ld	iy,(ix+6)
	ld	a,iyl
	or	a,a
	jr	z,_IsoBeforeChange.invalid
	bit_mask	IS_ENABLED,(iy+device.find)
	jr	z,_IsoBeforeChange.noDevice
	ld	de,(iy+device.endpoints)
	bit	0,e
	jr	nz,_IsoBeforeChange.noDevice
	push	ix
	ld	ix,dummyHead
_IsoBeforeChange.loop:
	ld	a,(de)
	inc	a
	jr	z,_IsoBeforeChange.next
	dec	a
	ld	ixh,a
	bit_mask	endpoint.flags.hostIso,(ix+(endpoint.flags-endpoint))
	jr	z,_IsoBeforeChange.next
	ld	a,(_IsoChangeAll)
	or	a,a
	jr	nz,_IsoBeforeChange.remove
	ld	a,(_IsoChangeInterface)
	cp	a,(ix+(endpoint.offset-endpoint))
	jr	nz,_IsoBeforeChange.next
_IsoBeforeChange.remove:
	call	_CleanupEndpoint
	jr	nz,_IsoBeforeChange.fail
_IsoBeforeChange.next:
	inc	e
	ld	a,e
	and	a,31
	jr	nz,_IsoBeforeChange.loop
	pop	ix
	pop	iy
_IsoBeforeChange.ok:
	ld	hl,0
	xor	a,a
	ret
_IsoBeforeChange.fail:
	pop	ix
	pop	iy
	ret
_IsoBeforeChange.invalid:
	pop	iy
	ld	hl,USB_ERROR_INVALID_PARAM
	or	a,1
	ret
_IsoBeforeChange.noDevice:
	pop	iy
	ld	hl,USB_ERROR_NO_DEVICE
	or	a,1
	ret
