	.assume	adl=1

	.set	ti.JForceCmd                , 0x020164
	.set	ti.Mov9b                    , 0x0202FC
	.set	ti.Mov8b                    , 0x020304
	.set	ti.Mov9ToOP1                , 0x020320
	.set	ti.MovFROP1                 , 0x02032C
	.set	ti.MemChk                   , 0x0204FC
	.set	ti.ChkFindSym               , 0x02050C
	.set	ti.InsertMem                , 0x020514
	.set	ti.EnoughMem                , 0x02051C
	.set	ti.DelMem                   , 0x020590
	.set	ti.PopRealO1                , 0x0205DC
	.set	ti.ErrNotEnoughMem          , 0x02072C
	.set	ti.ErrMemory                , 0x020768
	.set	ti.PushErrorHandler         , 0x020798
	.set	ti.PopErrorHandler          , 0x02079C
	.set	ti.ParseInp                 , 0x020F00
	.set	ti.GetParse                 , 0x020F0C
	.set	ti.SaveParse                , 0x020F10
	.set	ti.FindApp                  , 0x0210FC
	.set	ti.SkipAppHeader            , 0x021104
	.set	ti.FindAppStart             , 0x021108
	.set	ti.DisableAPD               , 0x021134
	.set	ti.SetParserHook            , 0x02149C
	.set	ti.ClrParserHook            , 0x0214A0
	.set	ti.DeleteTempPrograms       , 0x0214C0
	.set	ti.ForceFullScreen          , 0x021528
	.set	ti.LoadDEInd_s              , 0x021D9C
	.set	ti.ChkInRam                 , 0x021F98
	.set	ti.flags                    , 0xD00080
	.set	ti.tempSP                   , 0xD0053F
	.set	ti.kbdGetKy                 , 0xD0058D
	.set	ti.OP1                      , 0xD005F8
	.set	ti.onSP                     , 0xD007FA
	.set	ti.errNo                    , 0xD008DF
	.set	ti.appErr2                  , 0xD025B6
	.set	ti.FPSbase                  , 0xD0258A
	.set	ti.FPS                      , 0xD0258D
	.set	ti.OPBase                   , 0xD02590
	.set	ti.OPS                      , 0xD02593
	.set	ti.parserHookPtr            , 0xD025F9
	.set	ti.pixelShadow              , 0xD031F6
	.set	ti.asm_prgm_size            , 0xD0118C
	.set	ti.stackBot                 , 0xD1987E
	.set	ti.userMem                  , 0xD1A881
	.set	ti.cursorImage              , 0xE30800
	.set	ti.kClear                   , 0x09
	.set	ti.tExtTok                  , 0xEF
	.set	ti.ProgObj                  , 0x05
	.set	ti.tAsm84CeCmp              , 0x7B
	.set	ti.tAsm84CePrgm             , 0x7A
	.set	ti.hookflags4               , 0x36
	.set	ti.parserHookActive         , 0x1
	.set	ti.ParsFlag2                , 0x7
	.set	ti.numOP1                   , 0x0
	.set	ti.newDispF                 , 0x8
	.set	ti.allowProgTokens          , 0x1
	.set	ti.apdFlags                 , 0x8
	.set	ti.apdAble                  , 0x2
	.set	ti.progExecuting            , 0x1
	.set	ti.cmdFlags                 , 0xC
	.set	ti.cmdExec                  , 0x6
	.set	ti.onFlags                  , 0x9
	.set	ti.onInterrupt              , 0x4
	.set	ti.textFlags                , 0x5
	.set	ti.textEraseBelow           , 0x1
	.set	ti.textScrolled             , 0x2
	.set	ti.textInverse              , 0x3

#if HAS_APPLICATION
	.set	ti.ReloadAppEntryVecs       , 0x021DC4
	.set	ti.kExtApps                 , 0x58
	.set	ti.AppSetup                 , 0x021148
	.set	ti.cxCurApp                 , 0xD007E0
	.set	ti.APIFlg                   , 0x28
	.set	ti.appRunning               , 4
	.set	app_name                    , 0xD0082E
#endif

	.section	.text._os_RunPrgm
	.global	_os_RunPrgm
	.type	_os_RunPrgm, @function

_os_RunPrgm:
	ld	hl, ___runprgm_reloc_start
	ld	de, ti.cursorImage
	ld	bc, ___runprgm_reloc_len
	ldir
	ld	iy, ti.flags
	; Save APD before exit handlers can change it. The fresh stub
	; already clears apdAble on return for a caller with APD disabled.
	bit	ti.apdAble, (iy + ti.apdFlags)
	jr	z, .L.apd_saved
	ld	a, 0xD6			; set 2, (iy + ti.apdFlags)
	ld	(stub.flags.apdFlags), a
.L.apd_saved:
	pop	de
	pop	hl
	push	hl
	push	de
	ld	a, ti.ProgObj
	ld	de, ___prgm_to_run
	ld	(de), a
	inc	de
	call	ti.Mov8b
#if HAS_APPLICATION
	; TI-OS can overwrite OP1 before app entry. Find the caller by
	; code address and save its name and base for the return stub.
	ld	hl, _os_RunPrgm
	call	ti.FindApp
	jr	nz, .L.found_app
	ld	hl, -1
	ret
.L.found_app:
	ld	(stub.app_base), hl
	call	ti.SkipAppHeader
#else
	ld	hl, ___prgm_caller
#endif
	ld	de, stub.prgm
	call	ti.Mov9b
	ld	hl, ___prgm_to_run
	call	find_prgm
	jr	nc, .L.found_prgm
	sbc	hl, hl
	ret
.L.found_prgm:
	ld	a, (ti.OP1)
	ld	(___prgm_to_run), a
	ld	(___prgm_to_run_size), de
	ld	a, (hl)
	cp	a, ti.tExtTok
	jr	nz, .L.run_basic_prgm
	inc	hl
	ld	a, (hl)
	cp	a, ti.tAsm84CeCmp
	jr	z, .L.run_asm_prgm
	;jr	.L.run_basic_prgm

.L.run_basic_prgm:
	call	.L.push_user_data
	jp	launch_basic_prgm

.L.run_asm_prgm:
	inc	hl
	ld	a, (hl)			; if 0, indicates a C program with retval
	sbc	hl, hl
	or	a, a
	jr	nz, .L.not_c
	ld	(stub.basic_c_smc), hl
.L.not_c:
	ld	l, 64
	add	hl, de
	ld	de, (ti.asm_prgm_size)
	sbc	hl, de
	jr	c, .L.enough_mem
	call	ti.EnoughMem
	jr	nc, .L.enough_mem
	sbc	hl, hl
	dec	hl
	ret
.L.enough_mem:
	call	.L.push_user_data
	jp	launch_asm_prgm

.L.push_user_data:
	ld	iy, 3			; exit() doesn't unwind stack so "safe"
	add	iy, sp
	ld	hl, (iy + 12)		; callback
#if HAS_APPLICATION
	ld	(stub.callback), hl
	; Reuse the top of the app stack even for chained callbacks. The old
	; return into Flash must be discarded in case the app moves.
	ld	bc, (iy + 9)
	ld	hl, (ti.onSP)
#else
	add	hl, de
	or	a, a
	sbc	hl, de
	ld	de, stub.callback
	jr	nz, .L.has_callback
	dec	de
	ld	hl, ((-(stub.callback - stub.error + 1)) << 8) | $18	; jr stub.error
.L.has_callback:
	ex	de, hl
	ld	(hl), de
	ld	bc, (iy + 9)
	ld	(push_stub.data_size), bc
	ld	hl, (_exit.sp)
#endif
	or	a, a
	sbc	hl, bc			; resets carry
	push	hl
	pop	de
	dec	hl
	dec	hl
	dec	hl
	ld	(_exit.sp), hl
	sbc	hl, hl
	adc	hl, bc			; resets carry
	ld	hl, (iy + 6)
	pop	iy
	di				; disable to prevent modifying moved stack data
	jr	z, .L.done_move
	sbc	hl, de
	jr	c, .L.lddr
	add	hl, de
	ldir
	jr	.L.done_move
.L.lddr:
	ex	de, hl
	add	hl, bc
	dec	hl
	ex	de, hl
	add	hl, de
	lddr
.L.done_move:
	ld	hl, (_exit.sp)
	ld	(hl), iy		; fake return
#if HAS_APPLICATION
	ld	sp, hl			; keep exit handlers below the copied data
#endif
	ld	iy, ti.flags
	or	a, a
	sbc	hl, hl
	jp	___exithl		; should return to caller

; ---------------------------------------------------------------
; relocated functions
; ---------------------------------------------------------------

	.section	.runprgm.reloc, "awx", @progbits
launch_asm_prgm:
	call	delete_running_prgm
	call	setup_prgm_state
	call	ti.DisableAPD
	call	push_stub
	ld	de, (___prgm_to_run_size)
	ld	hl, ti.userMem
	ex	de, hl
	call	ti.InsertMem
	ld	hl, ___prgm_to_run
	call	find_prgm
	jr	c, .L.fatal
	inc	hl
	inc	hl
	ld	de, ti.userMem
	ld	bc, (___prgm_to_run_size)
	ld	(ti.asm_prgm_size), bc
	ldir
	ld	hl, ___prgm_to_run
	call	ti.Mov9ToOP1
	jp	ti.userMem
.L.fatal:
	ld	de, (___prgm_to_run_size)
	ld	hl, ti.userMem
	call	ti.DelMem
	jp	ti.ErrMemory

launch_basic_prgm:
	call	delete_running_prgm
	call	setup_prgm_state
	; Input and Prompt can switch contexts inside ParseInp. Leave the
	; existing hook in place. TI-OS 5.8.3+ rejects RAM hooks there.
	xor	a, a
	ld	(push_stub.skip_save), a
	ld	(stub.skip_restore), a
	call	push_stub
	; 2nd+Quit from Input or Prompt goes straight to Home, bypassing
	; the stub that restores the caller's APD setting.
	set	ti.apdAble, (iy + ti.apdFlags)
	ld	hl, ___prgm_to_run
	set	ti.allowProgTokens, (iy + ti.newDispF)
	set	ti.cmdExec, (iy + ti.cmdFlags)
	call	ti.Mov9ToOP1
	jp	ti.ParseInp

setup_save_parser_hook:
	or	a, a
	sbc	hl, hl
	bit	ti.parserHookActive, (iy + ti.hookflags4)
	jr	z, .L.not_set
	ld	hl, (ti.parserHookPtr)
.L.not_set:
	ld	(stub.prev_hook), hl
	ret

setup_prgm_state:
	call	setup_save_parser_hook
	xor	a, a
	ld	(ti.kbdGetKy), a
	ld	a, 0xCE			; set
	bit	ti.allowProgTokens, (iy + ti.newDispF)
	jr	nz, .L.setAllowProgTokens
	res	ti.numOP1, (iy + ti.ParsFlag2)
	ld	a, 0x8E			; res
.L.setAllowProgTokens:
	ld	(stub.flags.newDispF), a
	ld	a, 0xF6			; set
	bit	ti.cmdExec, (iy + ti.cmdFlags)
	jr	nz, .L.setCmdExec
	ld	a, 0xB6			; res
.L.setCmdExec:
	ld	(stub.flags.cmdFlags), a
	ret

delete_running_prgm:
	ld	iy, ti.flags
	ld	hl, ti.userMem
	ld	de, (ti.asm_prgm_size)
	call	ti.DelMem
	or	a, a
	sbc	hl, hl
	ld	(ti.asm_prgm_size), hl
	ret

push_stub:
	pop	hl
	ld	(push_stub.ret), hl
#if !HAS_APPLICATION
	ld	hl, stub.prgm
	call	find_prgm
	ld	(push_stub.stub_prgm_size), de
#endif
	ld	(push_stub.prev_sp), sp
	ld	hl, -9
	add	hl, sp
	ld	sp, hl
	ld	(push_stub.stub_prgm), hl
	ex	de, hl
	ld	hl, stub.prgm
	ld	bc, 9
	ldir
	ld	hl, -(stub.len - 9)
	add	hl, sp
	ld	sp, hl
	ld	(push_stub.stub_normal), hl
	push	hl
	ld	bc, stub.error_handler - stub.normal
	add	hl, bc
	ld	(push_stub.stub_error_handler), hl
	pop	hl
	ex	de, hl
	ld	hl, stub
	ld	bc, stub.len
	ldir
	ld	hl, 0
.equ	push_stub.prev_sp, $-3
	push	hl
#if !HAS_APPLICATION
	ld	hl, 0
.equ	push_stub.data_size, $-3
	push	hl
#endif
	ld	hl, 0
.equ	push_stub.stub_prgm, $-3
	push	hl
#if !HAS_APPLICATION
	ld	hl, 0
.equ	push_stub.stub_prgm_size, $-3
	push	hl
#endif
	call	ti.SaveParse
	jr	.L.saved
.equ	push_stub.skip_save, $-1
	; Stop unwinds to the outermost ParseInp. Give BASIC its own
	; parser stacks so that Stop returns here, even from a subprogram.
	; SaveParse above guarantees both byte counts are nonzero.
	ld	hl, (ti.OPBase)
	ld	de, (ti.OPS)
	or	a, a
	sbc	hl, de
	inc	de
	call	save_stack
	dec	hl
	ld	(ti.OPS), hl
	ld	hl, (ti.FPS)
	ld	de, (ti.FPSbase)
	or	a, a
	sbc	hl, de
	ld	(ti.FPS), de
	call	save_stack
.L.saved:
	ld	hl, 0
.equ	push_stub.stub_error_handler, $-3
	call	ti.PushErrorHandler
	ld	hl, 0
.equ	push_stub.stub_normal, $-3
	push	hl
	jp	0
.equ	push_stub.ret, $-3

; Copy HL bytes from DE onto the CPU stack followed by their count.
save_stack:
	pop	ix
	push	hl
	pop	bc
	or	a, a
	sbc	hl, hl
	sbc	hl, bc
	add	hl, sp
	jp	nc, ti.ErrMemory
	push	de
	ld	de, ti.stackBot + 512	; leave room for the parser and interrupts
	or	a, a
	sbc	hl, de
	jp	c, ti.ErrMemory
	add	hl, de
	pop	de
	ld	sp, hl
	ex	de, hl
	push	bc
	ldir
	jp	(ix)

find_prgm:
	call	ti.Mov9ToOP1
	call	ti.ChkFindSym
	ret	c
	call	ti.ChkInRam
	ex	de, hl
	jr	z, .L.prgm_in_ram
	ld	de, 9
	add	hl, de
	ld	e, (hl)
	add	hl, de
	inc	hl
.L.prgm_in_ram:
	call	ti.LoadDEInd_s
	or	a, a
	ret

stub:
stub.normal:
	xor	a, a
	sbc	hl, hl
.equ	stub.basic_c_smc, $-3
	ld	(ti.cursorImage), hl
	ld	iy, ti.flags
	call	ti.PopErrorHandler
	jr	.L.no_error
stub.error_handler:
	or	a, a
	sbc	hl, hl
	ld	l, a
	ld	(ti.cursorImage), hl
.L.no_error:
	ld	iy, ti.flags
	set	ti.allowProgTokens, (iy + ti.newDispF)
.equ	stub.flags.newDispF, $-1
	set	ti.cmdExec, (iy + ti.cmdFlags)
.equ	stub.flags.cmdFlags, $-1
	res	ti.textInverse, (iy + ti.textFlags)
	res	ti.onInterrupt, (iy + ti.onFlags)
	res	ti.numOP1, (iy + ti.ParsFlag2)
#if HAS_APPLICATION
	; Match the OS app launch flags before restoring the parser hook.
	call	ti.AppSetup
	set	ti.appRunning, (iy + ti.APIFlg)
	set	6, (iy + ti.APIFlg)
	res	0, (iy + 0x2C)
#endif
	call	ti.ClrParserHook
	ld	hl, 0
.equ	stub.prev_hook, $-3
	ld	a, (hl)
	cp	a, $83
	call	z, ti.SetParserHook
	ld	hl, (ti.asm_prgm_size)
	add	hl, de
	or	a, a
	sbc	hl, de
	ex	de, hl
	ld	hl, ti.userMem
	call	nz, ti.DelMem
	jr	.L.restored
.equ	stub.skip_restore, $-1
	; BASIC can allocate variables and move either stack base.
	pop	hl
	push	hl
	call	ti.ErrNotEnoughMem
	pop	bc
	ld	hl, 0
	add	hl, sp
	ld	de, (ti.FPSbase)
	ldir
	ld	sp, hl
	ld	(ti.FPS), de
	pop	hl
	push	hl
	call	ti.ErrNotEnoughMem
	pop	bc
	ld	hl, (ti.OPBase)
	or	a, a
	sbc	hl, bc
	ld	(ti.OPS), hl
	inc	hl
	ex	de, hl
	ld	hl, 0
	add	hl, sp
	ldir
	ld	sp, hl
.L.restored:
	call	ti.PopRealO1
	call	ti.GetParse
	res	ti.apdAble, (iy + ti.apdFlags)
.equ	stub.flags.apdFlags, $-1
#if HAS_APPLICATION
	xor	a, a
	sbc	hl, hl
	ld	(ti.asm_prgm_size), hl
	; Reload the OS vectors and app flags. The context ID is separate.
	call	ti.ReloadAppEntryVecs
	ld	a, ti.kExtApps
	ld	(ti.cxCurApp), a
	pop	hl
	push	hl
	; The name already lives in the stack copy of the stub.
	ld	de, app_name
	call	ti.Mov8b
	xor	a, a
	ld	(app_name + 8), a
	pop	hl
	call	ti.FindAppStart
	jr	nc, .L.found
	ld	a, ti.kClear		; no safe return address if the app is gone
	jp	ti.JForceCmd
#else
	pop	de			; size of return program -- shouldn't change?
	push	de
	call	ti.ErrNotEnoughMem
	pop	hl
	ld	(ti.asm_prgm_size), hl
	ld	de, ti.userMem
	call	ti.InsertMem
	pop	hl			; stub program to return
	call	ti.Mov9ToOP1
	call	ti.ChkFindSym
	jr	nc, .L.found
stub.error:
	pop	bc
	pop	hl
	add	hl, bc
	ld	sp, hl			; os should delete created program
	ret
#endif
.L.found:
#if HAS_APPLICATION
	; Apply the change in app base to both Flash addresses. The CRT
	; handles a null callback before applying DE to the callback in BC.
	ld	de, 0
.equ	stub.app_base, $-3
	sbc	hl, de			; FindAppStart cleared carry
	ex	de, hl
	ld	hl, ___app_resume
	add	hl, de
	ld	bc, 0
.equ	stub.callback, $-3
	pop	ix			; copied user data
	di
	ld	sp, ix
	jp	(hl)
#else
	call	ti.ChkInRam
	ex	de, hl
	jr	z, .L.in_ram
	ld	de, 9
	add	hl, de
	ld	e, (hl)
	add	hl, de
	inc	hl
.L.in_ram:
	inc	hl
	inc	hl
	inc	hl
	inc	hl
	ld	bc, (ti.asm_prgm_size)
	ld	de, ti.userMem
	ldir
	ld	de, 0
.equ	stub.callback, $-3
	pop	bc			; data size
	pop	hl			; data
	di
	ld	sp, hl
	push	bc
	push	de			; push callback address
	scf
	ld	hl, (ti.cursorImage)
	push	hl			; push retval
	sbc	hl, hl
	push	hl			; return of -1 should never occur
	jp	ti.userMem
	.zero	3			; padding bytes for sp change
#endif
stub.prgm:
	.zero	9
.equ	stub.len, $-stub

___prgm_to_run:
	.zero	9
___prgm_to_run_size:
	.d24	0

#if !HAS_APPLICATION
	.section	.data.___prgm_caller
	.global	___prgm_caller
___prgm_caller:
	.zero	9
#endif

	.extern	___exithl
	.extern	_exit.sp
	.extern	_exit.offset
