# Single-source config.h, .config.sig, .build.sig, and Source SDK object-cache path.

CONFIG_KEYS := $(BOARD_KEYS) $(KERNEL_KEYS) $(OS_KEYS) $(DRIVERS_KEYS) $(FS_KEYS) $(LIBC_KEYS)

define CONFIG_CONTENT
#ifndef CONFIG_H
#define CONFIG_H

/* Auto-generated compile-time configuration. Do not edit by hand. */
$(foreach k,$(CONFIG_KEYS),#define $(k) $($(k))
)
#endif /* CONFIG_H */
endef

CONFIG_SIG := $(strip $(foreach k,$(CONFIG_KEYS),$(k)=$($(k))))

# In Source SDK mode, cache compiled OS objects under build/<target>/<toolchain>/<build>/<hash>/.
ifeq ($(SDK_MODE),1)
CACHE_SIG    := $(TARGET)|$(BUILD)|$(TOOLCHAIN)|$(CONFIG_SIG)|$(ENABLE_LTO)|$(ENABLE_RUNTIME_CHECKS)|$(KERNEL_MODULES)|$(OS_SERVICES)|$(DRIVERS)|$(FILESYSTEMS)|$(LIBS)|CC=$(CC)|CC_VERSION=$(CC_VERSION)|AS=$(AS)|AR=$(AR)|CSTD=$(CSTD)|OPT_LEVEL=$(OPT_LEVEL)|ARCH_CPU_FLAGS=$(ARCH_CPU_FLAGS)|LIBC_STR_CFLAGS=$(LIBC_STR_CFLAGS)
CACHE_HASH   := $(if $(strip $(DO_CONFIG_SYNC)),$(shell printf '%s\n' '$(subst ','\'',$(CACHE_SIG))' | sha256sum | cut -c1-12),nocfg)
OS_BUILD_DIR := build/$(TARGET)/$(TOOLCHAIN)/$(BUILD)/$(CACHE_HASH)
CFG_INC_DIR  := $(OS_BUILD_DIR)/config_include
OBJ_DIR      := $(OS_BUILD_DIR)/obj
KERNEL_DIR   := $(OS_BUILD_DIR)/kernel
KERNEL_LIB   := $(KERNEL_DIR)/libkernel.a
OUT_BIN      := $(OUT_DIR)/$(notdir $(OUT_BIN))
else ifneq ($(filter command line environment,$(origin OUT_DIR)),)
OUT_BIN      := $(OUT_DIR)/$(notdir $(OUT_BIN))
endif

BUILD_SIG := $(TARGET)|$(BUILD)|$(TOOLCHAIN)|$(CONFIG_SIG)|$(ENABLE_LTO)|$(ENABLE_RUNTIME_CHECKS)|$(KERNEL_MODULES)|$(OS_SERVICES)|$(DRIVERS)|$(FILESYSTEMS)|$(LIBS)|CC=$(CC)|CC_VERSION=$(CC_VERSION)|CXX=$(CXX)|CXX_VERSION=$(CXX_VERSION)|AS=$(AS)|LD=$(LD)|AR=$(AR)|NM=$(NM)|OBJCOPY=$(OBJCOPY)|SIZE=$(SIZE)|CSTD=$(CSTD)|CXXSTD=$(CXXSTD)|OPT_LEVEL=$(OPT_LEVEL)|ARCH_CPU_FLAGS=$(ARCH_CPU_FLAGS)|HAL_CFLAGS=$(HAL_CFLAGS)|LIBC_STR_CFLAGS=$(LIBC_STR_CFLAGS)

ifneq ($(strip $(DO_CONFIG_SYNC)),)
CONFIG_PREV := $(strip $(if $(wildcard $(CFG_INC_DIR)/.config.sig),$(file < $(CFG_INC_DIR)/.config.sig),))
ifneq ($(CONFIG_SIG),$(CONFIG_PREV))
$(shell mkdir -p $(CFG_INC_DIR))
$(file >$(CFG_INC_DIR)/.config.sig,$(CONFIG_SIG))
$(file >$(CFG_INC_DIR)/config.h,$(CONFIG_CONTENT))
endif
BUILD_PREV := $(strip $(if $(wildcard $(OS_BUILD_DIR)/.build.sig),$(file < $(OS_BUILD_DIR)/.build.sig),))
ifneq ($(BUILD_SIG),$(BUILD_PREV))
$(shell mkdir -p $(OS_BUILD_DIR))
$(file >$(OS_BUILD_DIR)/.build.sig,$(BUILD_SIG))
endif
endif

$(OS_BUILD_DIR)/.build.sig:
	@$(call MKDIR_P,$(OS_BUILD_DIR))
	@printf '%s\n' '$(BUILD_SIG)' > $@

$(CFG_INC_DIR)/config.h: boards/$(TARGET)/board.mk Makefile mk/config.mk
	@$(call MKDIR_P,$(CFG_INC_DIR))
	@printf '#ifndef CONFIG_H\n#define CONFIG_H\n\n/* Auto-generated compile-time configuration. Do not edit by hand. */\n' > $@.tmp
	@$(foreach k,$(CONFIG_KEYS),printf '#define $(k) %s\n' '$($(k))' >> $@.tmp;)
	@printf '#endif /* CONFIG_H */\n' >> $@.tmp
	@$(call CMP_UPDATE,$@.tmp,$@)
	@printf '%s\n' '$(CONFIG_SIG)' > $(CFG_INC_DIR)/.config.sig
