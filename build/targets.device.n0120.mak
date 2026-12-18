epsilon_flavors_n0120 = $(foreach flavor,$(epsilon_flavors),$(flavor).A $(flavor).B)

define rule_for_epsilon_flavor_n0120
$$(BUILD_DIR)/epsilon.$(1).A.$$(EXE): $$(call flavored_object_for,$$(epsilon_src),$(1))
$$(BUILD_DIR)/epsilon.$(1).A.$$(EXE): LDSCRIPT = ion/src/device/n0120/bootloader.A.ld
$$(BUILD_DIR)/epsilon.$(1).B.$$(EXE): $$(call flavored_object_for,$$(epsilon_src),$(1))
$$(BUILD_DIR)/epsilon.$(1).B.$$(EXE): LDSCRIPT = ion/src/device/n0120/bootloader.B.ld
endef

$(BUILD_DIR)/epsilon.A.$(EXE): $(call flavored_object_for,$(epsilon_src))
$(BUILD_DIR)/epsilon.A.$(EXE): LDSCRIPT = ion/src/device/n0120/bootloader.A.ld

$(BUILD_DIR)/epsilon.B.$(EXE): $(call flavored_object_for,$(epsilon_src))
$(BUILD_DIR)/epsilon.B.$(EXE): LDSCRIPT = ion/src/device/n0120/bootloader.B.ld

$(foreach flavor,$(epsilon_flavors),$(eval $(call rule_for_epsilon_flavor_n0120,$(flavor))))

HANDY_TARGETS = $(foreach flavor,$(epsilon_flavors_n0120),epsilon.$(flavor))
HANDY_TARGETS += epsilon.A epsilon.B

.PHONY: epsilon
epsilon: $(BUILD_DIR)/epsilon.onboarding.A.bin
.DEFAULT_GOAL := epsilon

.PHONY: %_flash
%_flash: $(BUILD_DIR)/%.dfu
	@echo "DFU     $@"
	@echo "INFO    About to flash your N0120 (LibreCalc bootloader)."
	@echo "        Enter DFU mode in LibreCalc and connect your calculator via USB."
	$(Q) until $(PYTHON) build/device/dfu.py -l | grep -E "0483:a291|0483:df11" > /dev/null 2>&1; do sleep 2;done
	$(Q) $(PYTHON) build/device/dfu.py -u $(word 1,$^)
