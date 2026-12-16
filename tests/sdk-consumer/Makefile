# Standalone SDK consumer Makefile (must have zero dependency on KokoOS OS source tree).

SDK_ROOT ?=
ifeq ($(strip $(SDK_ROOT)),)
$(error SDK_ROOT must point to an unpacked KokoOS SDK directory)
endif

include $(SDK_ROOT)/kokoos-sdk.mk

OUT_DIR ?= build
APP_BIN := $(OUT_DIR)/sdk_consumer$(SDK_EXE_EXT)
C_OBJ := $(OUT_DIR)/main.o
CPP_OBJ := $(OUT_DIR)/sdk_cpp.o

.PHONY: all run clean

all: $(APP_BIN)

$(C_OBJ): main.c
	@mkdir -p $(dir $@)
	@$(SDK_CC) $(SDK_CFLAGS) $(SDK_CPPFLAGS) -c $< -o $@

$(CPP_OBJ): main.cpp
	@mkdir -p $(dir $@)
	@$(SDK_CXX) $(SDK_CXXFLAGS) $(SDK_CPPFLAGS) -c $< -o $@

$(APP_BIN): $(C_OBJ) $(CPP_OBJ)
	@mkdir -p $(dir $@)
	@$(SDK_CC) $(SDK_LDFLAGS) $(if $(SDK_LDSCRIPT),-T$(SDK_LDSCRIPT),) $^ $(SDK_LIBS) -o $@

run: $(APP_BIN)
	@$(APP_BIN)

clean:
	@rm -rf $(OUT_DIR)
