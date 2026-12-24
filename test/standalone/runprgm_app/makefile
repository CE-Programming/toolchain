NAME = RUNAPP
APPLICATION = YES

include $(shell cedev-config --makefile)

PYTHON ?= $(if $(filter Windows_NT,$(OS)),python,python3)
DATA_TESTS = $(addprefix test-data-,0 3 4 8192 8193 32768)

.PHONY: test-layout test-runprgm-layout $(DATA_TESTS)
test-layout: test-runprgm-layout $(DATA_TESTS)

test-runprgm-layout: $(BINDIR)/$(TARGET)
	$(Q)$(PYTHON) check_layout.py $(BINDIR)/$(TARGETOBJ) $< --runprgm

# Give each variant its own build directories so parallel builds are independent.
$(DATA_TESTS): test-data-%:
	$(Q)$(MAKE) target SRCDIR=layout OBJDIR=$(OBJDIR)/$* BINDIR=$(BINDIR)/$* \
		CFLAGS="$(CFLAGS) -DDATA_SIZE=$*"
	$(Q)$(PYTHON) check_layout.py $(BINDIR)/$*/$(TARGETOBJ) $(BINDIR)/$*/$(TARGET) $*

# Requires a ROM that accepts unsigned apps and lists RUNAPP second in the Apps menu.
.PHONY: test-app
test-app: test-runprgm-layout
	$(Q)$(CEMUTEST) $(call QUOTE_ARG,$(call FORWARD_PATH,$(CURDIR)/app.json))
