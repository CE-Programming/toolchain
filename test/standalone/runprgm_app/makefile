NAME = RUNAPP
APPLICATION = YES

include $(shell cedev-config --makefile)

# Requires a RUNAPP second in the Apps menu. Keep this opt-in for the standard program tests.
.PHONY: test-app
test-app: $(BINDIR)/$(TARGET)
	$(Q)$(CEMUTEST) $(call QUOTE_ARG,$(call FORWARD_PATH,$(CURDIR)/app.json))
