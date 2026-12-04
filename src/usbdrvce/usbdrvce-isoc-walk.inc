; SPDX-License-Identifier: LGPL-3.0-or-later
.macro iso_skip_link link, skip, done
	bit 0,\link
	jr nz,\done
	bit 1,\link
	jr z,.Liso_normalize\@
	bit 2,\link
	jr z,\done
.Liso_normalize\@:
	res 1,\link
	set 2,\link
	jr \skip
.endm
