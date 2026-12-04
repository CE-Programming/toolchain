# Copyright (C) 2015-2026 CE Programming
#
# This program is free software; you can redistribute it and/or
# modify it under the terms of the GNU Lesser General Public
# License as published by the Free Software Foundation; either
# version 3 of the License, or (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
# Lesser General Public License for more details.
#
# You should have received a copy of the GNU Lesser General Public License
# along with this program; if not, write to the Free Software Foundation,
# Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

LIB_NAME := usbdrvce
LIB_ASM_DEPS := usbdrvce-exports.inc usbdrvce-isoc.inc usbdrvce-isoc-walk.inc usbdrvce-host-isoc.inc ../include/usb-descriptors.inc

include ../library.mk

# Opt-in experiments; clean when changing any option.
ifeq ($(ISO_HOST_EXPERIMENT),1)
EZASFLAGS += --defsym ISO_HOST_EXPERIMENT=1
endif
ifeq ($(ISO_COALESCE_EXPERIMENT),1)
EZASFLAGS += --defsym ISO_COALESCE_EXPERIMENT=1
endif
ifeq ($(ISO_HOST_IN_EXPERIMENT),1)
EZASFLAGS += --defsym ISO_HOST_IN_EXPERIMENT=1
endif
ifeq ($(ISO_IN_RESIDUAL_EMULATOR),1)
EZASFLAGS += --defsym ISO_IN_RESIDUAL_EMULATOR=1
endif

ifeq ($(ISO_QUIESCENT_EXPERIMENT),1)
EZASFLAGS += --defsym ISO_QUIESCENT_EXPERIMENT=1
endif
