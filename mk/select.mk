# Component manifest loading, validation, and explicit source collection.

VALID_TARGETS := host armv7em_qemu
VALID_BUILDS  := debug release

ifeq ($(filter $(TARGET),$(VALID_TARGETS)),)
$(error Unsupported TARGET='$(TARGET)'; valid: $(VALID_TARGETS))
endif
ifeq ($(filter $(BUILD),$(VALID_BUILDS)),)
$(error Unsupported BUILD='$(BUILD)'; valid: $(VALID_BUILDS))
endif

NON_CONFIG_GOALS := clean components-list apps-list apps-fetch check-boundaries check-config check-apps check-docs docs web
DO_CONFIG_SYNC   := $(if $(filter clean,$(MAKECMDGOALS)),,$(if $(MAKECMDGOALS),$(filter-out $(NON_CONFIG_GOALS),$(MAKECMDGOALS)),firmware))

MODULE_MANIFESTS := \
	boards/$(TARGET)/board.mk \
	kernel/module.mk \
	os/module.mk \
	drivers/module.mk \
	fs/module.mk \
	lib/libc/module.mk

$(foreach m,$(MODULE_MANIFESTS),$(if $(wildcard $(m)),,$(error Missing build manifest '$(m)')))

include boards/$(TARGET)/board.mk
include mk/toolchain.mk
include kernel/module.mk
include os/module.mk
include drivers/module.mk
include fs/module.mk
include lib/libc/module.mk

VALID_KMODS       := $(KERNEL_VALID_MODULES)
VALID_OS_SERVICES := $(OS_VALID_SERVICES)
VALID_DRIVERS     := $(DRIVERS_VALID)
VALID_FILESYSTEMS := $(FS_VALID)
VALID_LIBS        := $(LIBS_VALID)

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

BUILD_DEBUG            := $(if $(filter debug,$(BUILD)),1,0)
ENABLE_SYNC            := $(if $(filter sync,$(KERNEL_MODULES)),1,0)
ENABLE_DYN_TASK        := $(if $(filter dyn_task,$(KERNEL_MODULES)),1,0)
ENABLE_TASK_JOIN       := $(if $(filter join,$(KERNEL_MODULES)),1,0)
ENABLE_TASK_ERRNO      := $(if $(filter task_errno,$(KERNEL_MODULES)),1,0)
ENABLE_STACK_GUARD     := $(if $(filter stack_guard,$(KERNEL_MODULES)),1,0)
ENABLE_PERIODIC_TICK   := $(if $(filter periodic_tick,$(KERNEL_MODULES)),1,0)
ENABLE_CONDVAR         := $(ENABLE_SYNC)
MUTEX_PRIORITY_INHERIT := $(ENABLE_SYNC)

ENABLE_APP_HOOKS   := $(if $(filter app_hooks,$(OS_SERVICES)),1,0)
ENABLE_SLEEP_HOOKS := $(if $(filter sleep_hooks,$(OS_SERVICES)),1,0)
ENABLE_EVENTS      := $(if $(filter events,$(OS_SERVICES)),1,0)
ENABLE_APP_SPAWN   := $(if $(filter app_spawn,$(OS_SERVICES)),1,0)
ENABLE_POSIX       := $(if $(filter posix,$(OS_SERVICES)),1,0)
ENABLE_DEVFS       := $(if $(filter devfs,$(FILESYSTEMS)),1,0)
ENABLE_LIBC        := $(if $(filter libc,$(LIBS)),1,0)

# --- Explicit component source lists ---
BOARD_SRCS := $(BOARD_CORE_SRCS)
ifneq ($(CPU_ARCH),host)
ifeq ($(ENABLE_PERIODIC_TICK),0)
BOARD_SRCS += $(BOARD_TIMER_SRCS)
endif
endif

OS_SRCS := $(OS_CORE_SRCS)
ifeq ($(ENABLE_SYNC),1)
OS_SRCS += $(OS_SYNC_SRCS)
endif
ifneq ($(strip $(APPS)$(filter app_hooks sleep_hooks events app_spawn,$(OS_SERVICES))),)
OS_SRCS += $(OS_APPS_SRCS)
endif
ifeq ($(ENABLE_POSIX),1)
OS_SRCS += $(OS_POSIX_SRCS)
endif

DRIVER_SRCS := $(foreach d,$(DRIVERS),$(DRIVER_SRCS_$(d)) $(if $(filter host,$(CPU_ARCH)),$(DRIVER_HOST_SRCS_$(d)),))
FS_SRCS     := $(foreach f,$(FILESYSTEMS),$(FS_SRCS_$(f)))
LIB_SRCS    := $(foreach l,$(LIBS),$(LIB_SRCS_$(l)))

COMP_C_SRCS := $(BOARD_SRCS) $(OS_SRCS) $(DRIVER_SRCS) $(FS_SRCS) $(LIB_SRCS)

KERNEL_C_CORE_SRCS := $(addprefix kernel/,$(KERNEL_CORE_SRCS))
KERNEL_ARCH_C_SRCS := $(addprefix kernel/,$(KERNEL_ARCH_C_SRCS_$(CPU_ARCH)))
KERNEL_ARCH_S_SRCS := $(addprefix kernel/,$(KERNEL_ARCH_S_SRCS_$(CPU_ARCH)))
KERNEL_MOD_SRCS    := $(addprefix kernel/,$(foreach m,$(KERNEL_MODULES),$(KERNEL_MOD_SRC_$(m))))
