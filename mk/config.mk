# Single config.h, .config.sig, and .build.sig generation.

CONFIG_KEYS := \
	TARGET_HOST TARGET_ARMV7EM BUILD_DEBUG COUNTER_HZ ENABLE_PERIODIC_TICK \
	MAX_TASKS MAX_PRIORITIES DEFAULT_STACK_SIZE IDLE_STACK_SIZE \
	ENABLE_SYNC MUTEX_PRIORITY_INHERIT ENABLE_CONDVAR ENABLE_DYN_TASK \
	ENABLE_TASK_JOIN ENABLE_TASK_ERRNO ENABLE_STACK_GUARD \
	ENABLE_APP_HOOKS ENABLE_SLEEP_HOOKS ENABLE_EVENTS ENABLE_APP_SPAWN \
	ENABLE_POSIX ENABLE_DEVFS ENABLE_LIBC ENABLE_PRINTF_64 PRINTF_BUF_SIZE \
	HAS_FPU HAS_MPU HAS_DMA HAS_DSP HAS_CRC KERNEL_IRQ_PRIO

define CONFIG_CONTENT
#ifndef CONFIG_H
#define CONFIG_H

/* Auto-generated compile-time configuration. Do not edit by hand. */
$(foreach k,$(CONFIG_KEYS),#define $(k) $($(k))
)
#endif /* CONFIG_H */
endef

CONFIG_SIG := $(strip $(foreach k,$(CONFIG_KEYS),$(k)=$($(k))))
BUILD_SIG  := $(TARGET)|$(BUILD)|$(TOOLCHAIN)|$(CONFIG_SIG)|$(ENABLE_LTO)|$(EXAMPLE_TESTS)|$(EXAMPLE_BENCHMARK)|$(APPS)|$(KERNEL_MODULES)|$(OS_SERVICES)|$(DRIVERS)|$(FILESYSTEMS)|$(LIBS)|CC=$(CC)|CC_VERSION=$(CC_VERSION)|CXX=$(CXX)|CXX_VERSION=$(CXX_VERSION)|AS=$(AS)|LD=$(LD)|AR=$(AR)|NM=$(NM)|OBJCOPY=$(OBJCOPY)|SIZE=$(SIZE)|CSTD=$(CSTD)|CXXSTD=$(CXXSTD)|OPT_LEVEL=$(OPT_LEVEL)|CFLAGS=$(CFLAGS)|CXXFLAGS=$(CXXFLAGS)|ASFLAGS=$(ASFLAGS)|LDFLAGS=$(LDFLAGS)|LDLIBS=$(LDLIBS)|HAL_CFLAGS=$(HAL_CFLAGS)|LIBC_STR_CFLAGS=$(LIBC_STR_CFLAGS)

ifneq ($(strip $(DO_CONFIG_SYNC)),)
CONFIG_PREV := $(strip $(if $(wildcard $(CFG_INC_DIR)/.config.sig),$(file < $(CFG_INC_DIR)/.config.sig),))
ifneq ($(CONFIG_SIG),$(CONFIG_PREV))
$(shell mkdir -p $(CFG_INC_DIR))
$(file >$(CFG_INC_DIR)/.config.sig,$(CONFIG_SIG))
$(file >$(CFG_INC_DIR)/config.h,$(CONFIG_CONTENT))
endif
BUILD_PREV := $(strip $(if $(wildcard $(BUILD_DIR)/.build.sig),$(file < $(BUILD_DIR)/.build.sig),))
ifneq ($(BUILD_SIG),$(BUILD_PREV))
$(shell mkdir -p $(BUILD_DIR))
$(file >$(BUILD_DIR)/.build.sig,$(BUILD_SIG))
endif
endif

$(BUILD_DIR)/.build.sig:
	@$(call MKDIR_P,$(BUILD_DIR))
	@printf '%s\n' '$(BUILD_SIG)' > $@

$(CFG_INC_DIR)/config.h: boards/$(TARGET)/board.mk Makefile mk/config.mk
	@$(call MKDIR_P,$(CFG_INC_DIR))
	@printf '#ifndef CONFIG_H\n#define CONFIG_H\n\n/* Auto-generated compile-time configuration. Do not edit by hand. */\n' > $@.tmp
	@$(foreach k,$(CONFIG_KEYS),printf '#define $(k) %s\n' '$($(k))' >> $@.tmp;)
	@printf '#endif /* CONFIG_H */\n' >> $@.tmp
	@$(call CMP_UPDATE,$@.tmp,$@)
	@printf '%s\n' '$(CONFIG_SIG)' > $(CFG_INC_DIR)/.config.sig
