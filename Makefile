TARGET          ?= host
BUILD           ?= debug
TOOLCHAIN       ?= gcc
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
ifneq ($(filter apps-fetch,$(MAKECMDGOALS)),apps-fetch)
$(foreach a,$(APPS),$(if $(wildcard apps/$(a)/Makefile),,$(error Selected app 'apps/$(a)' is missing or has no Makefile; run 'make apps-fetch APPS=$(a)' if it is a submodule in .gitmodules)))
endif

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

BUILD_DIR   := build/$(TARGET)/$(TOOLCHAIN)/$(BUILD)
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

CONFIG_SIG := $(strip $(foreach k,$(CONFIG_KEYS),$(k)=$($(k))))
BUILD_SIG  := $(TARGET)|$(BUILD)|$(TOOLCHAIN)|$(CONFIG_SIG)|$(ENABLE_LTO)|$(EXAMPLE_TESTS)|$(EXAMPLE_BENCHMARK)|$(APPS)|$(KERNEL_MODULES)|$(OS_SERVICES)|$(DRIVERS)|$(FILESYSTEMS)|$(LIBS)|CC=$(CC)|CC_VERSION=$(shell $(CC) --version 2>/dev/null | sed -n '1p')|CXX=$(CXX)|CXX_VERSION=$(shell $(CXX) --version 2>/dev/null | sed -n '1p')|AS=$(AS)|LD=$(LD)|AR=$(AR)|NM=$(NM)|OBJCOPY=$(OBJCOPY)|SIZE=$(SIZE)|CSTD=$(CSTD)|CXXSTD=$(CXXSTD)|OPT_LEVEL=$(OPT_LEVEL)|CFLAGS=$(CFLAGS)|CXXFLAGS=$(CXXFLAGS)|ASFLAGS=$(ASFLAGS)|LDFLAGS=$(LDFLAGS)|LDLIBS=$(LDLIBS)|HAL_CFLAGS=$(HAL_CFLAGS)|LIBC_STR_CFLAGS=$(LIBC_STR_CFLAGS)
NON_CONFIG_GOALS := clean components-list apps-list apps-fetch check-boundaries check-config check-apps check-docs docs web
DO_CONFIG_SYNC := $(if $(filter clean,$(MAKECMDGOALS)),,$(if $(MAKECMDGOALS),$(filter-out $(NON_CONFIG_GOALS),$(MAKECMDGOALS)),firmware))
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

.PHONY: all firmware components-list components-build apps-list apps-fetch apps-build sdk check-sdk check-config check-apps check-map check-reproducible check-docs test run qemu qemu-debug size check-boundaries docs web clean rebuild FORCE

all: firmware
firmware: $(OUT_BIN)

FORCE:

check-config:
	@printf '  CONFIG OK (TARGET=%s BUILD=%s TOOLCHAIN=%s)\n' '$(TARGET)' '$(BUILD)' '$(TOOLCHAIN)'

check-apps:
	@for a in $(APPS); do \
		[ -f "apps/$$a/Makefile" ] || { printf "Missing apps/%s/Makefile\n" "$$a" >&2; exit 1; }; \
	done
	@printf '  APPS OK (%s)\n' '$(if $(strip $(APPS)),$(APPS),(none))'

components-list:
	@printf 'TARGET:         %s (valid: %s)\n' '$(TARGET)' '$(VALID_TARGETS)'
	@printf 'BUILD:          %s (valid: %s)\n' '$(BUILD)' '$(VALID_BUILDS)'
	@printf 'KERNEL_MODULES: %s (valid: %s)\n' '$(if $(strip $(KERNEL_MODULES)),$(KERNEL_MODULES),(none))' '$(VALID_KMODS)'
	@printf 'OS_SERVICES:    %s (valid: %s)\n' '$(if $(strip $(OS_SERVICES)),$(OS_SERVICES),(none))' '$(VALID_OS_SERVICES)'
	@printf 'DRIVERS:        %s (valid: %s)\n' '$(if $(strip $(DRIVERS)),$(DRIVERS),(none))' '$(VALID_DRIVERS)'
	@printf 'FILESYSTEMS:    %s (valid: %s)\n' '$(if $(strip $(FILESYSTEMS)),$(FILESYSTEMS),(none))' '$(VALID_FILESYSTEMS)'
	@printf 'LIBS:           %s (valid: %s)\n' '$(if $(strip $(LIBS)),$(LIBS),(none))' '$(VALID_LIBS)'

apps-list:
	@{ \
		for d in apps/*/; do [ -d "$$d" ] || continue; n=$${d#apps/}; echo "$${n%/}"; done; \
		git config --file .gitmodules --get-regexp '^submodule\..*\.path$$' 2>/dev/null | awk '{print $$2}' | sed -n 's#^apps/##p'; \
	} | sort -u | while IFS= read -r name; do \
		[ -n "$$name" ] || continue; \
		sel=no; for s in $(APPS); do [ "$$s" = "$$name" ] && sel=yes; done; \
		state=unfetched; [ -f "apps/$$name/Makefile" ] && state=ready; \
		printf '%-16s state=%-10s selected=%s\n' "$$name" "$$state" "$$sel"; \
	done

apps-fetch:
	@if [ -z "$(strip $(APPS))" ]; then \
		printf 'No APPS selected; specify APPS="<name ...>" to fetch submodule apps.\n'; \
	else \
		paths=""; \
		for a in $(APPS); do \
			if grep -q "path = apps/$$a" .gitmodules 2>/dev/null; then \
				if [ -f "apps/$$a/Makefile" ] && { [ -f "apps/$$a/.git" ] || [ -d "apps/$$a/.git" ]; }; then \
					printf 'App apps/%s is already initialized locally.\n' "$$a"; \
				else \
					paths="$$paths apps/$$a"; \
				fi; \
			elif [ -f "apps/$$a/Makefile" ]; then \
				printf 'App apps/%s is already present locally.\n' "$$a"; \
			else \
				printf "Error: app 'apps/%s' is not declared in .gitmodules\n" "$$a" >&2; \
				exit 1; \
			fi; \
		done; \
		if [ -n "$$paths" ]; then \
			git submodule update --init -- $$paths; \
		fi; \
	fi

$(BUILD_DIR)/.build.sig:
	@$(call MKDIR_P,$(BUILD_DIR))
	@printf '%s\n' '$(BUILD_SIG)' > $@

$(CFG_INC_DIR)/config.h: boards/$(TARGET)/config.mk Makefile
	@$(call MKDIR_P,$(CFG_INC_DIR))
	@printf '#ifndef CONFIG_H\n#define CONFIG_H\n' > $@.tmp
	@$(foreach k,$(CONFIG_KEYS),printf '#define $(k) %s\n' '$($(k))' >> $@.tmp;)
	@printf '#endif /* CONFIG_H */\n' >> $@.tmp
	@$(call CMP_UPDATE,$@.tmp,$@)
	@printf '%s\n' '$(CONFIG_SIG)' > $(CFG_INC_DIR)/.config.sig

KERNEL_SRC_DEPS := kernel/Makefile \
	$(wildcard kernel/include/*.h kernel/src/*.c kernel/src/*.h \
	           kernel/modules/*.c kernel/arch/$(CPU_ARCH)/*.c \
	           kernel/arch/$(CPU_ARCH)/*.h kernel/arch/$(CPU_ARCH)/*.S)

$(KERNEL_LIB): $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig $(KERNEL_SRC_DEPS)
	@+$(MAKE) --no-print-directory -C kernel \
		TARGET=$(TARGET) BUILD=$(BUILD) TOOLCHAIN=$(TOOLCHAIN) ENABLE_LTO=$(ENABLE_LTO) \
		KERNEL_MODULES="$(KERNEL_MODULES)" \
		OUT_DIR="$(CURDIR)/$(KERNEL_DIR)" \
		KERNEL_CONFIG_INC="$(CURDIR)/$(CFG_INC_DIR)"

$(OBJ_DIR)/boards/%: EXTRA_INC := $(OS_INC_FLAGS)
$(OBJ_DIR)/os/%: EXTRA_INC := $(OS_INC_FLAGS)
$(OBJ_DIR)/drivers/%: EXTRA_INC := $(PUB_INC_FLAGS)
$(OBJ_DIR)/fs/%: EXTRA_INC := $(PUB_INC_FLAGS)
$(OBJ_DIR)/lib/%: EXTRA_INC := $(PUB_INC_FLAGS)

$(OBJ_DIR)/drivers/tty_host.o: drivers/tty_host.c $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(HAL_CFLAGS) -I$(CURDIR)/$(CFG_INC_DIR) -MMD -MP -c $< -o $@

$(OBJ_DIR)/lib/libc/string.o: lib/libc/string.c $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) $(LIBC_STR_CFLAGS) $(PUB_INC_FLAGS) -MMD -MP -c $< -o $@

$(filter-out $(OBJ_DIR)/drivers/tty_host.o $(OBJ_DIR)/lib/libc/string.o,$(COMP_OBJS)): $(OBJ_DIR)/%.o: %.c $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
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
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export SDK_FLAGS       := $(PUB_INC_FLAGS) $(if $(filter sync,$(KERNEL_MODULES)),-I$(CURDIR)/kernel/include,)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_OUT         := $(CURDIR)/$(BUILD_DIR)/apps/$(1)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_OBJECT      := $(CURDIR)/$(BUILD_DIR)/apps/$(1)/app_$(1).o
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_NAME        := $(1)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_CFLAGS      := $(if $(filter example,$(1)),$(if $(filter 1,$(EXAMPLE_BENCHMARK)),-DEXAMPLE_BENCHMARK=1,$(if $(filter 1,$(EXAMPLE_TESTS)),-DEXAMPLE_TESTS=1,)),)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig $(wildcard include/*.h) $(wildcard apps/$(1)/Makefile apps/$(1)/src/*.c apps/$(1)/src/*.cpp apps/$(1)/src/*.h apps/$(1)/src/*.S apps/$(1)/tests/*.c apps/$(1)/tests/*.cpp apps/$(1)/benchmark/*.c apps/$(1)/benchmark/*.h apps/$(1)/benchmark/ports/kokoos/*.c)
	@$(call MKDIR_P,$$(dir $$@))
	@echo "  APP  $(1)"
	@+$(MAKE) --no-print-directory -C apps/$(1)
endef
$(foreach a,$(APPS),$(eval $(call APP_RULE,$(a))))

apps-build: $(APP_OBJECTS)

$(OUT_BIN): $(BUILD_DIR)/.build.sig $(COMP_OBJS) $(APP_OBJECTS) $(KERNEL_LIB) $(if $(LDSCRIPT),$(LDSCRIPT),)
	@echo "  LD  $@"
	@$(CC) $(LDFLAGS) $(if $(LDSCRIPT),-T$(LDSCRIPT),) $(COMP_OBJS) $(APP_OBJECTS) $(KERNEL_LIB) $(LDLIBS) -o $@
ifneq ($(CPU_ARCH),host)
	@$(OBJCOPY) -O binary $@ $(BUILD_DIR)/os.bin
endif

SDK_VERSION  ?= dev
SDK_NAME     := kokoos-sdk-$(SDK_VERSION)-$(TARGET)
SDK_ROOT_DIR := $(BUILD_DIR)/sdk
SDK_STAGE    := $(SDK_ROOT_DIR)/$(SDK_NAME)
SDK_ARCHIVE  := $(BUILD_DIR)/$(SDK_NAME).tar.gz
SDK_SHA      := $(SDK_ARCHIVE).sha256
SDK_OS_LIB   := $(BUILD_DIR)/libos.a
SDK_LDS_NAME := $(if $(LDSCRIPT),$(notdir $(LDSCRIPT)),)
SDK_EX_MK    := $(if $(filter 1,$(ENABLE_POSIX)),include/posix,)
SDK_DOC_FILES := $(shell find docs -type f)

$(SDK_OS_LIB): $(BUILD_DIR)/.build.sig $(COMP_OBJS)
	@$(call MKDIR_P,$(dir $@))
	@rm -f $@
	@$(AR) rcs $@ $(COMP_OBJS)

$(SDK_ARCHIVE): $(BUILD_DIR)/.build.sig $(SDK_OS_LIB) $(KERNEL_LIB) $(CFG_INC_DIR)/config.h $(if $(LDSCRIPT),$(LDSCRIPT),) $(wildcard include/*.h include/*.hpp include/posix/*.h) kernel/include/sync_storage.h $(SDK_DOC_FILES)
	@rm -rf $(SDK_STAGE)
	@$(call MKDIR_P,$(SDK_STAGE)/include $(SDK_STAGE)/config_include $(SDK_STAGE)/lib $(SDK_STAGE)/ld)
	@cp include/*.h $(SDK_STAGE)/include/
	@cp include/*.hpp $(SDK_STAGE)/include/
	@if [ "$(ENABLE_SYNC)" = "1" ]; then cp kernel/include/sync_storage.h $(SDK_STAGE)/include/; fi
	@if [ "$(ENABLE_POSIX)" = "1" ]; then \
		mkdir -p $(SDK_STAGE)/include/posix && cp include/posix/*.h $(SDK_STAGE)/include/posix/; \
	fi
	@cp -R docs $(SDK_STAGE)/
	@cp $(CFG_INC_DIR)/config.h $(SDK_STAGE)/config_include/config.h
	@cp $(SDK_OS_LIB) $(SDK_STAGE)/lib/libos.a
	@cp $(KERNEL_LIB) $(SDK_STAGE)/lib/libkernel.a
	@if [ -n "$(LDSCRIPT)" ]; then cp $(LDSCRIPT) $(SDK_STAGE)/ld/$(SDK_LDS_NAME); fi
	@{ \
		printf '# Auto-generated KokoOS SDK contract (TARGET=%s BUILD=%s)\n' '$(TARGET)' '$(BUILD)'; \
		printf 'SDK_CC       := %s\n' '$(CC)'; \
		printf 'SDK_CXX      := %s\n' '$(CXX)'; \
		printf 'SDK_CFLAGS   := %s\n' '$(CFLAGS)'; \
		printf 'SDK_CXXFLAGS := %s\n' '$(CXXFLAGS)'; \
		printf 'SDK_LDFLAGS  := %s\n' '$(LDFLAGS)'; \
		printf 'SDK_CPPFLAGS := -I$$(SDK_ROOT)/config_include -I$$(SDK_ROOT)/include%s\n' '$(if $(filter 1,$(ENABLE_POSIX)), -I$$(SDK_ROOT)/include/posix,)'; \
		printf 'SDK_LIBS     := -Wl,--whole-archive $$(SDK_ROOT)/lib/libos.a -Wl,--no-whole-archive $$(SDK_ROOT)/lib/libkernel.a %s\n' '$(LDLIBS)'; \
		if [ -n "$(SDK_LDS_NAME)" ]; then \
			printf 'SDK_LDSCRIPT := $$(SDK_ROOT)/ld/%s\n' '$(SDK_LDS_NAME)'; \
		else \
			printf 'SDK_LDSCRIPT :=\n'; \
		fi; \
		printf 'SDK_EXE_EXT  := %s\n' '$(if $(filter host,$(CPU_ARCH)),$(HOST_EXE_EXT),.elf)'; \
	} > $(SDK_STAGE)/kokoos-sdk.mk
	@{ \
		source_clean=no; \
		if [ -z "$$(git status --porcelain 2>/dev/null)" ]; then source_clean=yes; fi; \
		api_sha256=$$(cd $(SDK_STAGE) && find include -type f \( -name '*.h' -o -name '*.hpp' \) -print0 | sort -z | xargs -0 sha256sum | sha256sum | cut -d' ' -f1); \
		compiler_version=$$($(CC) --version | sed -n '1p'); \
		printf 'sdk_version=%s\n' '$(SDK_VERSION)'; \
		printf 'os_commit=%s\n' "$$(git rev-parse HEAD 2>/dev/null || echo unknown)"; \
		printf 'source_clean=%s\n' "$$source_clean"; \
		printf 'target=%s\n' '$(TARGET)'; \
		printf 'build=%s\n' '$(BUILD)'; \
		printf 'toolchain=%s\n' '$(TOOLCHAIN)'; \
		printf 'compiler_version=%s\n' "$$compiler_version"; \
		printf 'api_sha256=%s\n' "$$api_sha256"; \
		printf 'config_sig=%s\n' '$(CONFIG_SIG)'; \
	} > $(SDK_STAGE)/sdk-info.txt
	@rm -f $(SDK_ARCHIVE) $(SDK_SHA)
	@tar --sort=name --mtime='@0' --owner=0 --group=0 --numeric-owner -cf - -C $(SDK_ROOT_DIR) $(SDK_NAME) | gzip -n > $(SDK_ARCHIVE)
	@(cd $(BUILD_DIR) && sha256sum $(SDK_NAME).tar.gz > $(SDK_NAME).tar.gz.sha256)
	@echo "  SDK $(SDK_ARCHIVE)"

sdk: $(SDK_ARCHIVE)

check-sdk: $(SDK_ARCHIVE)
	@(cd $(BUILD_DIR) && sha256sum -c $(SDK_NAME).tar.gz.sha256)
	@+set -eu; \
	tmp=$$(mktemp -d "$${TMPDIR:-/tmp}/kokoos-sdk-check.XXXXXX"); \
	trap 'rm -rf "$$tmp"' EXIT; \
	tar -xzf "$(abspath $(SDK_ARCHIVE))" -C "$$tmp"; \
	! find "$$tmp/$(SDK_NAME)/include" -name '*.h' | grep -qE '/(sched|arch|kernel_.*|accel)\.h$$'; \
	for header in include/*.h include/*.hpp; do \
		[ -f "$$header" ] || continue; \
		name=$$(basename "$$header"); \
		cmp -s "$$header" "$$tmp/$(SDK_NAME)/include/$$name" || { printf 'SDK header mismatch or omission: %s\n' "$$header" >&2; exit 1; }; \
	done; \
	if [ "$(ENABLE_POSIX)" = 1 ]; then \
		for header in include/posix/*.h; do \
			[ -f "$$header" ] || continue; \
			name=$$(basename "$$header"); \
			cmp -s "$$header" "$$tmp/$(SDK_NAME)/include/posix/$$name" || { printf 'SDK header mismatch or omission: %s\n' "$$header" >&2; exit 1; }; \
		done; \
	else \
		test ! -d "$$tmp/$(SDK_NAME)/include/posix"; \
	fi; \
	if [ "$(ENABLE_SYNC)" = 1 ]; then \
		cmp -s kernel/include/sync_storage.h "$$tmp/$(SDK_NAME)/include/sync_storage.h" || { printf 'SDK header mismatch or omission: sync_storage.h\n' >&2; exit 1; }; \
	else \
		test ! -f "$$tmp/$(SDK_NAME)/include/sync_storage.h"; \
	fi; \
	cp -R "$(CURDIR)/tests/sdk-consumer" "$$tmp/consumer"; \
	$(MAKE) --no-print-directory -C "$$tmp/consumer" \
		SDK_ROOT="$$tmp/$(SDK_NAME)" OUT_DIR="$$tmp/consumer-build" all; \
	test -s "$$tmp/consumer-build/sdk_consumer$(if $(filter host,$(CPU_ARCH)),$(HOST_EXE_EXT),.elf)"
	@echo "  SDK VERIFIED ($(SDK_NAME))"

check-map: $(BUILD_DIR)/.build.sig $(COMP_OBJS) $(APP_OBJECTS) $(KERNEL_LIB) $(if $(LDSCRIPT),$(LDSCRIPT),)
	@$(CC) $(LDFLAGS) -Wl,-Map=$(BUILD_DIR)/os.map $(if $(LDSCRIPT),-T$(LDSCRIPT),) $(COMP_OBJS) $(APP_OBJECTS) $(KERNEL_LIB) $(LDLIBS) -o $(OUT_BIN)
	@for s in .text .data .bss; do \
		grep -q "^$$s[[:space:]]" $(BUILD_DIR)/os.map || { printf "Missing section %s in map\n" "$$s" >&2; exit 1; }; \
	done
	@for sym in __start_apps __start_init_1 __start_init_2 __start_init_3 __start_devices; do \
		grep -q "$$sym" $(BUILD_DIR)/os.map || { printf "Missing section anchor %s in map\n" "$$sym" >&2; exit 1; }; \
	done
	@echo "  MAP OK ($(BUILD_DIR)/os.map)"

check-reproducible:
	@+set -eu; \
	if [ -n "$$(git status --porcelain)" ]; then \
		printf 'check-reproducible requires a clean Git checkout\n' >&2; exit 1; \
	fi; \
	tmp=$$(mktemp -d "$${TMPDIR:-/tmp}/kokoos-repro.XXXXXX"); \
	trap 'rm -rf "$$tmp"' EXIT; \
	commit=$$(git rev-parse HEAD); \
	checkout="$$tmp/checkout"; \
	for n in 1 2; do \
		rm -rf "$$checkout"; \
		git clone --quiet --no-hardlinks --no-checkout "$(CURDIR)" "$$checkout"; \
		git -C "$$checkout" checkout --quiet --detach "$$commit"; \
		git -C "$$checkout" submodule update --init -- kernel; \
		$(MAKE) --no-print-directory -C "$$checkout" sdk \
			TARGET="$(TARGET)" BUILD="$(BUILD)" TOOLCHAIN="$(TOOLCHAIN)" ENABLE_LTO="$(ENABLE_LTO)" \
			SDK_VERSION="$(SDK_VERSION)" APPS="$(APPS)" KERNEL_MODULES="$(KERNEL_MODULES)" \
			OS_SERVICES="$(OS_SERVICES)" DRIVERS="$(DRIVERS)" FILESYSTEMS="$(FILESYSTEMS)" LIBS="$(LIBS)" \
			COUNTER_HZ="$(COUNTER_HZ)" MAX_TASKS="$(MAX_TASKS)" MAX_PRIORITIES="$(MAX_PRIORITIES)" \
			DEFAULT_STACK_SIZE="$(DEFAULT_STACK_SIZE)" IDLE_STACK_SIZE="$(IDLE_STACK_SIZE)" \
			PRINTF_BUF_SIZE="$(PRINTF_BUF_SIZE)" ENABLE_PRINTF_64="$(ENABLE_PRINTF_64)" \
			HAS_FPU="$(HAS_FPU)" HAS_MPU="$(HAS_MPU)" HAS_DMA="$(HAS_DMA)" \
			HAS_DSP="$(HAS_DSP)" HAS_CRC="$(HAS_CRC)" KERNEL_IRQ_PRIO="$(KERNEL_IRQ_PRIO)" \
			CROSS_COMPILE="$(CROSS_COMPILE)" LLVM_TRIPLE="$(LLVM_TRIPLE)" CC="$(CC)" CXX="$(CXX)" \
			AS="$(AS)" LD="$(LD)" AR="$(AR)" NM="$(NM)" OBJCOPY="$(OBJCOPY)" SIZE="$(SIZE)" \
			CSTD="$(CSTD)" CXXSTD="$(CXXSTD)" OPT_LEVEL="$(OPT_LEVEL)" CFLAGS="$(CFLAGS)" \
			CXXFLAGS="$(CXXFLAGS)" ASFLAGS="$(ASFLAGS)" LDFLAGS="$(LDFLAGS)" LDLIBS="$(LDLIBS)" \
			HAL_CFLAGS="$(HAL_CFLAGS)" LIBC_STR_CFLAGS="$(LIBC_STR_CFLAGS)"; \
		cp "$$checkout/$(SDK_ARCHIVE)" "$$tmp/archive-$$n.tar.gz"; \
	done; \
	cmp -s "$$tmp/archive-1.tar.gz" "$$tmp/archive-2.tar.gz"
	@echo "  REPRODUCIBLE OK ($(SDK_NAME).tar.gz)"

test:
	@+$(MAKE) --no-print-directory -C kernel test TARGET=host BUILD=$(BUILD) TOOLCHAIN=$(TOOLCHAIN)
	@+$(MAKE) --no-print-directory firmware TARGET=host BUILD=$(BUILD) TOOLCHAIN=$(TOOLCHAIN) \
		APPS=example EXAMPLE_TESTS=1 \
		KERNEL_MODULES="sync dyn_task join task_errno stack_guard" \
		OS_SERVICES="app_hooks sleep_hooks events app_spawn" \
		DRIVERS="tty" FILESYSTEMS="devfs" LIBS="libc"
	@./build/host/$(TOOLCHAIN)/$(BUILD)/os > $(BUILD_DIR)/sdk_test.log && cat $(BUILD_DIR)/sdk_test.log && \
		grep -q '\[test_sdk_c\] ALL TESTS PASSED' $(BUILD_DIR)/sdk_test.log && \
		grep -q '\[test_sdk_cpp\] ALL TESTS PASSED' $(BUILD_DIR)/sdk_test.log
	@+$(MAKE) --no-print-directory -C apps/example test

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
	@command -v doxygen >/dev/null || { echo "doxygen is required for 'make docs'" >&2; exit 1; }
	@command -v dot >/dev/null || { echo "Graphviz dot is required for 'make docs'" >&2; exit 1; }
	doxygen Doxyfile
	@test -s build/docs/html/index.html

check-docs:
	python3 tools/check_docs.py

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
