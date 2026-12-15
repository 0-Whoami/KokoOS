TARGET          ?= host
BUILD           ?= debug
APPS            ?=
KERNEL_MODULES  ?=
OS_SERVICES     ?=
DRIVERS         ?=
FILESYSTEMS     ?=
LIBS            ?=

ifeq ($(ARCH),arm)
TARGET := armv7em_qemu
endif

VALID_TARGETS     := host armv7em_qemu
VALID_BUILDS      := debug release
VALID_KMODS       := sync dyn_task join task_errno stack_guard periodic_tick
VALID_OS_SERVICES := app_hooks sleep_hooks events app_spawn posix
VALID_DRIVERS     := tty
VALID_FILESYSTEMS := devfs
VALID_LIBS        := libc

ifeq ($(filter $(TARGET),$(VALID_TARGETS)),)
$(error Unsupported TARGET='$(TARGET)'; valid: $(VALID_TARGETS))
endif
ifeq ($(filter $(BUILD),$(VALID_BUILDS)),)
$(error Unsupported BUILD='$(BUILD)'; valid: $(VALID_BUILDS))
endif

define CHECK_LIST
$(if $(strip $(filter-out $(2),$(1))),$(error Unknown $(3): '$(filter-out $(2),$(1))'; valid: $(2)),)
$(foreach x,$(1),$(if $(word 2,$(filter $(x),$(1))),$(error Duplicate $(3) entry: '$(x)'),))
endef

$(eval $(call CHECK_LIST,$(KERNEL_MODULES),$(VALID_KMODS),KERNEL_MODULES))
$(eval $(call CHECK_LIST,$(OS_SERVICES),$(VALID_OS_SERVICES),OS_SERVICES))
$(eval $(call CHECK_LIST,$(DRIVERS),$(VALID_DRIVERS),DRIVERS))
$(eval $(call CHECK_LIST,$(FILESYSTEMS),$(VALID_FILESYSTEMS),FILESYSTEMS))
$(eval $(call CHECK_LIST,$(LIBS),$(VALID_LIBS),LIBS))
$(foreach a,$(APPS),$(if $(word 2,$(filter $(a),$(APPS))),$(error Duplicate APPS entry: '$(a)'),))
$(foreach a,$(APPS),$(if $(wildcard apps/$(a)/Makefile),,$(error Selected app 'apps/$(a)' is missing or has no Makefile)))

ifneq ($(filter events,$(OS_SERVICES)),)
ifeq ($(filter app_hooks,$(OS_SERVICES)),)
$(error OS_SERVICES=events requires app_hooks)
endif
endif

ifneq ($(filter posix,$(OS_SERVICES)),)
ifeq ($(filter sync,$(KERNEL_MODULES)),)
$(error OS_SERVICES=posix requires KERNEL_MODULES+=sync)
endif
ifeq ($(filter dyn_task,$(KERNEL_MODULES)),)
$(error OS_SERVICES=posix requires KERNEL_MODULES+=dyn_task)
endif
ifeq ($(filter join,$(KERNEL_MODULES)),)
$(error OS_SERVICES=posix requires KERNEL_MODULES+=join)
endif
endif

HOST_EXE_EXT :=
MKDIR_P      = mkdir -p $(1)
RM_RF        = rm -rf $(1)
CMP_UPDATE   = cmp -s $(1) $(2) || mv $(1) $(2); rm -f $(1)
RUN_CMD      = ./$(1)

BUILD_DIR   := build/$(TARGET)/$(BUILD)
CFG_INC_DIR := $(BUILD_DIR)/config_include
OBJ_DIR     := $(BUILD_DIR)/obj
KERNEL_DIR  := $(BUILD_DIR)/kernel
KERNEL_LIB  := $(KERNEL_DIR)/libkernel.a

include boards/$(TARGET)/config.mk

BUILD_DEBUG          := $(if $(filter debug,$(BUILD)),1,0)
ENABLE_SYNC          := $(if $(filter sync,$(KERNEL_MODULES)),1,0)
ENABLE_DYN_TASK      := $(if $(filter dyn_task,$(KERNEL_MODULES)),1,0)
ENABLE_TASK_JOIN     := $(if $(filter join,$(KERNEL_MODULES)),1,0)
ENABLE_TASK_ERRNO    := $(if $(filter task_errno,$(KERNEL_MODULES)),1,0)
ENABLE_STACK_GUARD   := $(if $(filter stack_guard,$(KERNEL_MODULES)),1,0)
ENABLE_PERIODIC_TICK := $(if $(filter periodic_tick,$(KERNEL_MODULES)),1,0)
ENABLE_CONDVAR       := $(ENABLE_SYNC)
MUTEX_PRIORITY_INHERIT := $(ENABLE_SYNC)

ENABLE_APP_HOOKS   := $(if $(filter app_hooks,$(OS_SERVICES)),1,0)
ENABLE_SLEEP_HOOKS := $(if $(filter sleep_hooks,$(OS_SERVICES)),1,0)
ENABLE_EVENTS      := $(if $(filter events,$(OS_SERVICES)),1,0)
ENABLE_APP_SPAWN   := $(if $(filter app_spawn,$(OS_SERVICES)),1,0)
ENABLE_POSIX       := $(if $(filter posix,$(OS_SERVICES)),1,0)
ENABLE_DEVFS       := $(if $(filter devfs,$(FILESYSTEMS)),1,0)
ENABLE_LIBC        := $(if $(filter libc,$(LIBS)),1,0)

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

POSIX_INC_FLAG := $(if $(filter 1,$(ENABLE_POSIX)),-I$(CURDIR)/include/posix,)
PUB_INC_FLAGS  := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/include $(POSIX_INC_FLAG)
OS_INC_FLAGS   := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/kernel/include -I$(CURDIR)/include $(POSIX_INC_FLAG)

# --- Explicitly selected source lists (unused components are never compiled) ---
BOARD_SRCS := $(wildcard boards/$(TARGET)/startup.c)
ifneq ($(CPU_ARCH),host)
ifeq ($(ENABLE_PERIODIC_TICK),0)
BOARD_SRCS += boards/$(TARGET)/timer.c
endif
endif

OS_SRCS := os/boot.c
ifeq ($(ENABLE_SYNC),1)
OS_SRCS += os/os_sync.c
endif
ifneq ($(strip $(APPS)$(filter app_hooks sleep_hooks events app_spawn,$(OS_SERVICES))),)
OS_SRCS += os/app_runtime.c
endif
ifeq ($(ENABLE_POSIX),1)
OS_SRCS += os/posix/posix_pthread.c os/posix/posix_io.c
endif

DRIVER_SRCS :=
ifneq ($(filter tty,$(DRIVERS)),)
DRIVER_SRCS += drivers/tty.c
ifeq ($(CPU_ARCH),host)
DRIVER_SRCS += drivers/tty_host.c
endif
endif

FS_SRCS :=
ifneq ($(filter devfs,$(FILESYSTEMS)),)
FS_SRCS += fs/file.c
endif

LIB_SRCS :=
ifneq ($(filter libc,$(LIBS)),)
LIB_SRCS += lib/libc/stdio.c lib/libc/stdlib.c lib/libc/string.c
endif

COMP_C_SRCS := $(BOARD_SRCS) $(OS_SRCS) $(DRIVER_SRCS) $(FS_SRCS) $(LIB_SRCS)
COMP_OBJS   := $(patsubst %,$(OBJ_DIR)/%.o,$(basename $(COMP_C_SRCS)))
DEPS        := $(COMP_OBJS:.o=.d)

APP_OBJECTS := $(foreach a,$(APPS),$(BUILD_DIR)/apps/$(a)/app_$(a).o)

.PHONY: all firmware components-list components-build apps-list apps-build test run qemu qemu-debug size check-boundaries docs web clean rebuild FORCE

all: firmware
firmware: $(OUT_BIN)

FORCE:

components-list:
	@printf 'TARGET:         %s (valid: %s)\n' '$(TARGET)' '$(VALID_TARGETS)'
	@printf 'BUILD:          %s (valid: %s)\n' '$(BUILD)' '$(VALID_BUILDS)'
	@printf 'KERNEL_MODULES: %s (valid: %s)\n' '$(if $(strip $(KERNEL_MODULES)),$(KERNEL_MODULES),(none))' '$(VALID_KMODS)'
	@printf 'OS_SERVICES:    %s (valid: %s)\n' '$(if $(strip $(OS_SERVICES)),$(OS_SERVICES),(none))' '$(VALID_OS_SERVICES)'
	@printf 'DRIVERS:        %s (valid: %s)\n' '$(if $(strip $(DRIVERS)),$(DRIVERS),(none))' '$(VALID_DRIVERS)'
	@printf 'FILESYSTEMS:    %s (valid: %s)\n' '$(if $(strip $(FILESYSTEMS)),$(FILESYSTEMS),(none))' '$(VALID_FILESYSTEMS)'
	@printf 'LIBS:           %s (valid: %s)\n' '$(if $(strip $(LIBS)),$(LIBS),(none))' '$(VALID_LIBS)'

apps-list:
	@for d in apps/*/; do \
		[ -d "$$d" ] || continue; \
		name=$${d#apps/}; name=$${name%/}; \
		sel=no; for s in $(APPS); do [ "$$s" = "$$name" ] && sel=yes; done; \
		state=unfetched; [ -f "$${d}Makefile" ] && state=ready; \
		printf '%-16s state=%-10s selected=%s\n' "$$name" "$$state" "$$sel"; \
	done

$(CFG_INC_DIR)/config.h: boards/$(TARGET)/config.mk Makefile FORCE
	$(if $(wildcard $(CFG_INC_DIR)/.),,$(shell $(call MKDIR_P,$(CFG_INC_DIR))))$(file >$@.tmp,$(CONFIG_CONTENT))
	@$(call CMP_UPDATE,$@.tmp,$@)

.PHONY: kernel-build
kernel-build: $(CFG_INC_DIR)/config.h
	@$(MAKE) --no-print-directory -C kernel \
		TARGET=$(TARGET) BUILD=$(BUILD) TOOLCHAIN=$(TOOLCHAIN) ENABLE_LTO=$(ENABLE_LTO) \
		KERNEL_MODULES="$(KERNEL_MODULES)" \
		OUT_DIR="$(CURDIR)/$(KERNEL_DIR)" \
		KERNEL_CONFIG_INC="$(CURDIR)/$(CFG_INC_DIR)"

$(KERNEL_LIB): kernel-build

$(OBJ_DIR)/boards/%: EXTRA_INC := $(OS_INC_FLAGS)
$(OBJ_DIR)/os/%: EXTRA_INC := $(OS_INC_FLAGS)
$(OBJ_DIR)/drivers/%: EXTRA_INC := $(PUB_INC_FLAGS)
$(OBJ_DIR)/fs/%: EXTRA_INC := $(PUB_INC_FLAGS)
$(OBJ_DIR)/lib/%: EXTRA_INC := $(PUB_INC_FLAGS)

$(OBJ_DIR)/drivers/tty_host.o: drivers/tty_host.c $(CFG_INC_DIR)/config.h
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(HAL_CFLAGS) -I$(CURDIR)/$(CFG_INC_DIR) -MMD -MP -c $< -o $@

$(OBJ_DIR)/lib/libc/string.o: lib/libc/string.c $(CFG_INC_DIR)/config.h
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) $(LIBC_STR_CFLAGS) $(PUB_INC_FLAGS) -MMD -MP -c $< -o $@

$(filter-out $(OBJ_DIR)/drivers/tty_host.o $(OBJ_DIR)/lib/libc/string.o,$(COMP_OBJS)): $(OBJ_DIR)/%.o: %.c $(CFG_INC_DIR)/config.h
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) $(EXTRA_INC) -MMD -MP -c $< -o $@

components-build: $(KERNEL_LIB) $(COMP_OBJS)

define APP_RULE
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_CC       := $(CC)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_CXX      := $(CXX)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_AS       := $(AS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_LD       := $(LD)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_CFLAGS   := $(CFLAGS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_CXXFLAGS := $(CXXFLAGS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_ASFLAGS  := $(ASFLAGS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export SDK_FLAGS       := $(PUB_INC_FLAGS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_OUT         := $(CURDIR)/$(BUILD_DIR)/apps/$(1)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_OBJECT      := $(CURDIR)/$(BUILD_DIR)/apps/$(1)/app_$(1).o
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_NAME        := $(1)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_CFLAGS      := $(if $(filter example,$(1)),$(if $(filter 1,$(EXAMPLE_BENCHMARK)),-DEXAMPLE_BENCHMARK=1,$(if $(filter 1,$(EXAMPLE_TESTS)),-DEXAMPLE_TESTS=1,)),)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: $(CFG_INC_DIR)/config.h FORCE
	@$(call MKDIR_P,$$(dir $$@))
	@echo "  APP  $(1)"
	@$(MAKE) --no-print-directory -C apps/$(1)
endef
$(foreach a,$(APPS),$(eval $(call APP_RULE,$(a))))

apps-build: $(APP_OBJECTS)

$(OUT_BIN): $(COMP_OBJS) $(APP_OBJECTS) $(KERNEL_LIB)
	@echo "  LD  $@"
	@$(CC) $(LDFLAGS) $(if $(LDSCRIPT),-T$(LDSCRIPT),) $(COMP_OBJS) $(APP_OBJECTS) $(KERNEL_LIB) -o $@
ifneq ($(CPU_ARCH),host)
	@$(OBJCOPY) -O binary $@ $(BUILD_DIR)/os.bin
endif

test:
	@$(MAKE) --no-print-directory -C kernel test TARGET=host BUILD=$(BUILD) TOOLCHAIN=$(TOOLCHAIN)
	@$(MAKE) --no-print-directory firmware TARGET=host BUILD=$(BUILD) TOOLCHAIN=$(TOOLCHAIN) \
		APPS=example EXAMPLE_TESTS=1 \
		KERNEL_MODULES="sync dyn_task join task_errno stack_guard" \
		OS_SERVICES="app_hooks sleep_hooks events app_spawn" \
		DRIVERS="tty" FILESYSTEMS="devfs" LIBS="libc"
	@./build/host/$(BUILD)/os > $(BUILD_DIR)/sdk_test.log && cat $(BUILD_DIR)/sdk_test.log && \
		grep -q '\[test_sdk_c\] ALL TESTS PASSED' $(BUILD_DIR)/sdk_test.log && \
		grep -q '\[test_sdk_cpp\] ALL TESTS PASSED' $(BUILD_DIR)/sdk_test.log
	@$(MAKE) --no-print-directory -C apps/example test

run: firmware
ifneq ($(CPU_ARCH),host)
	$(error "make run is only supported on host target")
endif
	@$(call RUN_CMD,$(OUT_BIN))

QEMU_FLAGS := -M mps2-an386 -cpu cortex-m4 -nographic -semihosting-config enable=on,target=native -kernel $(BUILD_DIR)/os.elf

ifeq ($(CPU_ARCH),host)
qemu qemu-debug:
	$(error "make $@ is only supported on ARM target (use TARGET=armv7em_qemu)")
else
qemu: firmware
	qemu-system-arm $(QEMU_FLAGS)

qemu-debug: firmware
	qemu-system-arm $(QEMU_FLAGS) -S -gdb tcp::1234
endif

size: firmware
	@$(SIZE) $(COMP_OBJS) $(KERNEL_LIB) $(APP_OBJECTS) $(OUT_BIN)

check-boundaries:
	@! grep -rnE '#include.*(usr/|os/|drivers/|fs/|lib/|include/|pthread\.h|errno\.h)' kernel/src kernel/modules kernel/include kernel/arch
	@! grep -rnE '#include.*(kernel/|sched\.h|arch\.h|kernel_config\.h|kernel_status\.h)' include/
	@! grep -rnE '#include.*(kernel/|sched\.h|arch\.h)' drivers/ fs/ lib/
	@echo "  BOUNDARIES OK"

docs:
	@$(call MKDIR_P,build/docs)
	doxygen Doxyfile

web:
	python3 web/build.py --repo-root . --out web/dist

clean:
	@$(call RM_RF,build compile_commands.json)
	@$(MAKE) --no-print-directory -C kernel clean

rebuild:
	@$(MAKE) --no-print-directory TARGET=$(TARGET) BUILD=$(BUILD) clean
	@$(MAKE) --no-print-directory TARGET=$(TARGET) BUILD=$(BUILD) TOOLCHAIN=$(TOOLCHAIN) ENABLE_LTO=$(ENABLE_LTO) \
		APPS="$(APPS)" KERNEL_MODULES="$(KERNEL_MODULES)" OS_SERVICES="$(OS_SERVICES)" \
		DRIVERS="$(DRIVERS)" FILESYSTEMS="$(FILESYSTEMS)" LIBS="$(LIBS)" firmware

-include $(DEPS)
