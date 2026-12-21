# Standalone Source SDK consumer Makefile (zero dependency on OS repo checkout).

SDK_DIR ?= $(HOME)/.cache/os-sdk
ifeq ($(strip $(SDK_DIR)),)
$(error SDK_DIR must point to an exported Source SDK directory)
endif
ifeq ($(wildcard $(SDK_DIR)/os-sdk.mk),)
$(error Missing $(SDK_DIR)/os-sdk.mk; run 'make sdk SDK_DIR=$(SDK_DIR)')
endif

OUT_DIR ?= build

.PHONY: all run clean

all:
	@$(MAKE) --no-print-directory -f $(SDK_DIR)/os-sdk.mk \
		APP_DIR="$(CURDIR)" OUT_DIR="$(abspath $(OUT_DIR))" \
		$(if $(TARGET),TARGET="$(TARGET)",) \
		$(if $(BUILD),BUILD="$(BUILD)",) \
		$(if $(TOOLCHAIN),TOOLCHAIN="$(TOOLCHAIN)",) \
		all

run: all
	@$(OUT_DIR)/os

clean:
	@rm -rf $(OUT_DIR)
