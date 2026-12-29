# ----------------------------
# Makefile Options
# ----------------------------

NAME = DEMO
ICON = icon.png
DESCRIPTION = "CE C Toolchain Demo"
COMPRESSED = NO
ARCHIVED = NO

# Allocating containers must link without the printf runtime.
HAS_PRINTF = NO

# Ensure virtual function handlers link without printf.
EXTRA_LDFLAGS += -u ___cxa_pure_virtual -u ___cxa_deleted_virtual

CFLAGS = -Wall -Wextra -ffreestanding -Oz
CXXFLAGS = -Wall -Wextra -ffreestanding -std=c++23 -Oz

# ----------------------------

include $(shell cedev-config --makefile)
