# Component selection, declarative app.mk resolution, validation, and source collection.

VALID_TARGETS := host armv7em_qemu armv6m_qemu
VALID_BUILDS  := debug release

ifeq ($(filter $(TARGET),$(VALID_TARGETS)),)
$(error Unsupported TARGET='$(TARGET)'; valid: $(VALID_TARGETS))
endif
ifeq ($(filter $(BUILD),$(VALID_BUILDS)),)
$(error Unsupported BUILD='$(BUILD)'; valid: $(VALID_BUILDS))
endif

NON_CONFIG_GOALS := clean components-list apps-list apps-fetch check-boundaries check-config check-apps check-docs docs web sdk
DO_CONFIG_SYNC   := $(if $(filter clean,$(MAKECMDGOALS)),,$(if $(MAKECMDGOALS),$(filter-out $(NON_CONFIG_GOALS),$(MAKECMDGOALS)),firmware))

MODULE_MANIFESTS := \
	boards/$(TARGET)/board.mk \
	kernel/module.mk \
	os/module.mk \
	drivers/tty/module.mk \
	fs/devfs/module.mk \
	lib/libc/module.mk \
	lib/posix/module.mk

$(foreach m,$(MODULE_MANIFESTS),$(if $(wildcard $(m)),,$(error Missing build manifest '$(m)')))

include boards/$(TARGET)/board.mk
include mk/toolchain.mk
include kernel/module.mk
include os/module.mk
include drivers/tty/module.mk
include fs/devfs/module.mk
include lib/libc/module.mk
include lib/posix/module.mk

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
$(foreach a,$(APPS),$(if $(wildcard apps/$(a)/app.mk apps/$(a)/Makefile),,$(error Selected app 'apps/$(a)' is missing or has no app.mk/Makefile; run 'make apps-fetch APPS=$(a)' if it is a submodule in .gitmodules)))
endif
$(foreach d,$(APP_DIR),$(if $(wildcard $(patsubst %/,%,$(d))/app.mk),,$(error Selected APP_DIR '$(d)' is missing or has no app.mk)))

# --- Declarative app.mk loading (isolated per app ID; no variable clobbering) ---
ALL_APP_IDS      :=
ALL_APP_REQUIRES :=
ALL_APP_HW       :=
ALL_APP_FEATURES :=
ALL_APP_MIN_KEYS :=
APPS_WITH_MK     :=

define LOAD_APP_MANIFEST
APP_NAME     :=
APP_SRCS     :=
APP_REQUIRES :=
APP_HW       :=
APP_FEATURES :=
APP_MIN_KEYS :=
APP_CFLAGS   :=
APP_CPPFLAGS :=
include $(2)/app.mk
APP_DIR_$(1)          := $(2)
APP_HAS_MANIFEST_$(1) := 1
APP_NAME_$(1)         := $$(or $$(APP_NAME),$(1))
APP_SRCS_$(1)         := $$(APP_SRCS)
APP_REQUIRES_$(1)     := $$(sort $$(APP_REQUIRES))
APP_HW_$(1)           := $$(sort $$(APP_HW))
APP_FEATURES_$(1)     := $$(APP_FEATURES)
APP_MIN_KEYS_$(1)     := $$(APP_MIN_KEYS)
APP_CFLAGS_$(1)       := $$(APP_CFLAGS)
APP_CPPFLAGS_$(1)     := $$(APP_CPPFLAGS)
ALL_APP_REQUIRES      += $$(APP_REQUIRES)
ALL_APP_HW            += $$(APP_HW)
ALL_APP_FEATURES      += $$(APP_FEATURES)
ALL_APP_MIN_KEYS      += $$(APP_MIN_KEYS)
APPS_WITH_MK          += $(1)
endef

define REGISTER_REPO_APP
ifneq ($(filter $(1),$(ALL_APP_IDS)),)
$$(error Duplicate app ID: '$(1)')
endif
ALL_APP_IDS  += $(1)
APP_DIR_$(1) := apps/$(1)
ifneq ($(wildcard apps/$(1)/app.mk),)
$$(eval $$(call LOAD_APP_MANIFEST,$(1),apps/$(1)))
else
APP_HAS_MANIFEST_$(1) :=
endif
endef

define REGISTER_EXT_APP
_EXT_DIR := $(patsubst %/,%,$(1))
_EXT_ID  := $$(notdir $$(_EXT_DIR))
ifneq ($$(filter $$(_EXT_ID),$$(ALL_APP_IDS)),)
$$(error Duplicate app ID: '$$(_EXT_ID)' (from APP_DIR='$(1)'))
endif
ALL_APP_IDS += $$(_EXT_ID)
$$(eval $$(call LOAD_APP_MANIFEST,$$(_EXT_ID),$$(_EXT_DIR)))
endef

$(foreach a,$(APPS),$(eval $(call REGISTER_REPO_APP,$(a))))
$(foreach d,$(APP_DIR),$(eval $(call REGISTER_EXT_APP,$(d))))

ALL_APPS_HAVE_MANIFEST := $(if $(ALL_APP_IDS),$(if $(filter-out $(APPS_WITH_MK),$(ALL_APP_IDS)),,1),)

# --- Hardware capability check ---
MISSING_HW := $(filter-out $(BOARD_HW),$(sort $(ALL_APP_HW)))
ifneq ($(strip $(MISSING_HW)),)
$(error Missing required hardware '$(MISSING_HW)' on TARGET='$(TARGET)' (BOARD_HW='$(BOARD_HW)'))
endif

# --- Pure GNU Make APP_REQUIRES resolution ---
VALID_APP_REQUIRES := console ipc timers fs posix app_spawn hooks sync dyn_task join task_errno stack_guard libc devfs tty
UNKNOWN_APP_REQS   := $(filter-out $(VALID_APP_REQUIRES),$(sort $(ALL_APP_REQUIRES)))
ifneq ($(strip $(UNKNOWN_APP_REQS)),)
$(error Unknown APP_REQUIRES token(s): '$(UNKNOWN_APP_REQS)'; valid: $(VALID_APP_REQUIRES))
endif

REQ_KMODS    := $(sort $(filter sync dyn_task join task_errno stack_guard,$(ALL_APP_REQUIRES)) \
                       $(if $(filter ipc,$(ALL_APP_REQUIRES)),sync,) \
                       $(if $(filter posix,$(ALL_APP_REQUIRES)),sync dyn_task join task_errno,))
REQ_SERVICES := $(sort $(filter hooks app_spawn,$(ALL_APP_REQUIRES)))
REQ_DRIVERS  := $(sort $(filter tty,$(ALL_APP_REQUIRES)) \
                       $(if $(filter console,$(ALL_APP_REQUIRES)),tty,))
REQ_FS       := $(sort $(filter devfs,$(ALL_APP_REQUIRES)) \
                       $(if $(filter fs,$(ALL_APP_REQUIRES)),devfs,))
REQ_LIBS     := $(sort $(filter libc posix,$(ALL_APP_REQUIRES)))

KERNEL_MODULES := $(sort $(KERNEL_MODULES) $(REQ_KMODS))
OS_SERVICES    := $(sort $(OS_SERVICES) $(REQ_SERVICES))
DRIVERS        := $(sort $(DRIVERS) $(REQ_DRIVERS))
FILESYSTEMS    := $(sort $(FILESYSTEMS) $(REQ_FS))
LIBS           := $(sort $(LIBS) $(REQ_LIBS))

ifneq ($(filter posix,$(LIBS)),)
ifeq ($(filter sync,$(KERNEL_MODULES)),)
$(error LIBS=posix requires KERNEL_MODULES+=sync)
endif
ifeq ($(filter dyn_task,$(KERNEL_MODULES)),)
$(error LIBS=posix requires KERNEL_MODULES+=dyn_task)
endif
ifeq ($(filter join,$(KERNEL_MODULES)),)
$(error LIBS=posix requires KERNEL_MODULES+=join)
endif
ifeq ($(filter task_errno,$(KERNEL_MODULES)),)
$(error LIBS=posix requires KERNEL_MODULES+=task_errno)
endif
endif

# --- OR-merge boolean APP_FEATURES (KEY=0|1); command line/env overrides win ---
define MERGE_FEATURE
_FK := $(firstword $(subst =, ,$(1)))
_FV := $(lastword $(subst =, ,$(1)))
ifeq ($$(filter 0 1,$$(_FV)),)
$$(error Invalid APP_FEATURES entry '$(1)'; expected KEY=0 or KEY=1)
endif
ifneq ($$(filter command line environment,$$(origin $$(_FK))),)
ifeq ($$(_FV),1)
ifneq ($$(strip $$($$(_FK))),1)
$$(error Feature conflict: app requires $$(_FK)=1 but $$(_FK)=$$($$(_FK)) was set)
endif
endif
else
ifeq ($$(FEAT_MERGED_$$(_FK)),1)
$$(_FK) := 1
else
FEAT_MERGED_$$(_FK) := $$(_FV)
$$(_FK) := $$(_FV)
endif
endif
endef
$(foreach kv,$(ALL_APP_FEATURES),$(eval $(call MERGE_FEATURE,$(kv))))

# --- Resolve configuration keys ---
BUILD_DEBUG           := $(if $(filter debug,$(BUILD)),1,0)
ENABLE_RUNTIME_CHECKS ?= $(if $(filter debug,$(BUILD)),1,0)
ENABLE_SYNC           := $(if $(filter sync,$(KERNEL_MODULES)),1,0)
ENABLE_DYN_TASK       := $(if $(filter dyn_task,$(KERNEL_MODULES)),1,0)
MAX_DYNAMIC_TASKS     ?= $(if $(filter 1,$(ENABLE_DYN_TASK)),4,0)
ENABLE_TASK_JOIN      := $(if $(filter join,$(KERNEL_MODULES)),1,0)
ENABLE_TASK_ERRNO     := $(if $(filter task_errno,$(KERNEL_MODULES)),1,0)
ENABLE_STACK_GUARD    := $(if $(filter stack_guard,$(KERNEL_MODULES)),1,0)
RR_SLICE_US           ?= 1000u

ENABLE_HOOKS     := $(if $(filter hooks,$(OS_SERVICES)),1,0)
ENABLE_APP_SPAWN := $(if $(filter app_spawn,$(OS_SERVICES)),1,0)
MAX_SPAWN_SLOTS  ?= $(if $(filter 1,$(ENABLE_APP_SPAWN)),4,0)
ENABLE_PI        ?= 0
ENABLE_RR        ?= 0
ifneq ($(filter timers,$(ALL_APP_REQUIRES)),)
ifneq ($(filter command line environment,$(origin ENABLE_TIMERS)),)
ifeq ($(ENABLE_TIMERS),0)
$(error Feature conflict: app requires 'timers' (ENABLE_TIMERS=1) but ENABLE_TIMERS=0 was set)
endif
endif
ENABLE_TIMERS ?= 1
else ifeq ($(ALL_APPS_HAVE_MANIFEST),1)
ENABLE_TIMERS ?= 0
else
ENABLE_TIMERS ?= 1
endif
ENABLE_CONDVAR    ?= $(ENABLE_SYNC)
ENABLE_EVENT      ?= 1
ENABLE_TASK_EXIT  ?= $(if $(filter 1,$(ENABLE_TASK_JOIN) $(ENABLE_APP_SPAWN) $(ENABLE_DYN_TASK)),1,0)
UNIQUE_PRIORITIES ?= $(if $(filter 0|0|0|0,$(ENABLE_PI)|$(ENABLE_RR)|$(ENABLE_APP_SPAWN)|$(ENABLE_DYN_TASK)),1,0)

# --- MAX-merge APP_MIN_KEYS (KEY=VAL); numeric compare via awk (zero Python) ---
STRIP_NUM = $(subst l,,$(subst L,,$(subst u,,$(subst U,,$(strip $(1))))))
define MERGE_MIN_KEY
_MK := $(firstword $(subst =, ,$(1)))
_MV := $(lastword $(subst =, ,$(1)))
_CV := $$(strip $$($$(_MK)))
_MV_NUM := $$(call STRIP_NUM,$$(_MV))
_CV_NUM := $$(call STRIP_NUM,$$(_CV))
ifeq ($$(_CV),)
$$(_MK) := $$(_MV)
else
_MV_GT := $$(shell awk 'BEGIN{print ($$(_MV_NUM)+0 > $$(_CV_NUM)+0) ? 1 : 0}')
ifeq ($$(_MV_GT),1)
ifneq ($$(filter command line environment,$$(origin $$(_MK))),)
$$(error Minimum key conflict: app requires $$(_MK)>=$$(_MV) but $$(_MK)=$$(_CV) was set)
endif
$$(_MK) := $$(_MV)
endif
endif
endef
$(foreach kv,$(ALL_APP_MIN_KEYS),$(eval $(call MERGE_MIN_KEY,$(kv))))

# --- Feature conflict checks ---
ifeq ($(ENABLE_PI),1)
ifneq ($(ENABLE_SYNC),1)
$(error ENABLE_PI=1 requires KERNEL_MODULES+=sync (ENABLE_SYNC=1))
endif
endif
ifeq ($(ENABLE_RR),1)
ifneq ($(ENABLE_TIMERS),1)
$(error ENABLE_RR=1 requires ENABLE_TIMERS=1)
endif
endif
ifeq ($(UNIQUE_PRIORITIES),1)
ifneq ($(filter 1,$(ENABLE_PI) $(ENABLE_RR) $(ENABLE_APP_SPAWN) $(ENABLE_DYN_TASK)),)
$(error UNIQUE_PRIORITIES=1 is incompatible with ENABLE_PI=1, ENABLE_RR=1, ENABLE_APP_SPAWN=1, or ENABLE_DYN_TASK=1)
endif
endif

ENABLE_POSIX        := $(if $(filter posix,$(LIBS)),1,0)
ENABLE_DEVFS        := $(if $(filter devfs,$(FILESYSTEMS)),1,0)
MAX_FILES           ?= $(if $(filter 1,$(ENABLE_DEVFS)),16,0)
ENABLE_LIBC         := $(if $(filter libc,$(LIBS)),1,0)
ENABLE_PRINTF_HEX   ?= 1
ENABLE_PRINTF_WIDTH ?= 1

# --- Explicit component source lists ---
BOARD_SRCS := $(BOARD_CORE_SRCS)
ifneq ($(CPU_ARCH),host)
ifeq ($(ENABLE_TIMERS),1)
BOARD_SRCS += $(BOARD_TIMER_SRCS)
endif
else
ifneq ($(filter tty,$(DRIVERS)),)
BOARD_SRCS += $(BOARD_TTY_SRCS)
endif
endif

OS_SRCS := $(OS_CORE_SRCS)
ifneq ($(filter hooks app_spawn,$(OS_SERVICES)),)
OS_SRCS += $(OS_APPS_SRCS)
endif

DRIVER_SRCS := $(foreach d,$(DRIVERS),$(DRIVER_SRCS_$(d)))
FS_SRCS     := $(foreach f,$(FILESYSTEMS),$(FS_SRCS_$(f)))
LIB_SRCS    := $(foreach l,$(LIBS),$(LIB_SRCS_$(l)))

COMP_C_SRCS := $(BOARD_SRCS) $(OS_SRCS) $(DRIVER_SRCS) $(FS_SRCS) $(LIB_SRCS)

KERNEL_C_CORE_SRCS := $(addprefix kernel/,$(KERNEL_CORE_SRCS))
ifneq ($(ENABLE_EVENT),1)
KERNEL_C_CORE_SRCS := $(filter-out kernel/src/event.c,$(KERNEL_C_CORE_SRCS))
endif
KERNEL_ARCH_C_SRCS := $(addprefix kernel/,$(KERNEL_ARCH_C_SRCS_$(CPU_ARCH)))
KERNEL_ARCH_S_SRCS := $(addprefix kernel/,$(KERNEL_ARCH_S_SRCS_$(CPU_ARCH)))
KERNEL_MOD_SRCS    := $(addprefix kernel/,$(foreach m,$(KERNEL_MODULES),$(KERNEL_MOD_SRC_$(m))))
