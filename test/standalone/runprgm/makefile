NAME = RUNTEST

include $(shell cedev-config --makefile)

# Stop alone, and Input A followed by Stop after a context switch.
BASIC_TESTS = $(BINDIR)/STOP.8xp $(BINDIR)/ASKSTOP.8xp
target: $(BASIC_TESTS)

$(BINDIR)/STOP.8xp: stop.csv
$(BINDIR)/ASKSTOP.8xp: askstop.csv
$(BASIC_TESTS):
	$(Q)$(call MKDIR,$(@D))
	$(Q)$(CONVBIN) -j csv -i $< -k 8xp -n $(basename $(@F)) -o $@
