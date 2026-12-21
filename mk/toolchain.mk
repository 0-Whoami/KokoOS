# Shared cross-toolchain configuration (GCC and Clang/LLVM).

TOOLCHAIN  ?= gcc
BUILD      ?= debug
ENABLE_LTO ?= $(if $(filter release,$(BUILD)),1,0)

SET_TOOL = $(if $(filter command line environment,$(origin $(1))),,$(eval $(1) := $(2)))

ifeq ($(TOOLCHAIN),clang)
LLVM_TARGET_FLAG := $(if $(LLVM_TRIPLE),--target=$(LLVM_TRIPLE),)
$(call SET_TOOL,CC,clang $(LLVM_TARGET_FLAG))
$(call SET_TOOL,CXX,clang++ $(LLVM_TARGET_FLAG))
$(call SET_TOOL,AS,clang $(LLVM_TARGET_FLAG))
$(call SET_TOOL,LD,$(if $(shell command -v ld.lld 2>/dev/null),ld.lld,$(CROSS_COMPILE)ld))
$(call SET_TOOL,AR,$(if $(shell command -v llvm-ar 2>/dev/null),llvm-ar,$(CROSS_COMPILE)ar))
$(call SET_TOOL,NM,$(if $(shell command -v llvm-nm 2>/dev/null),llvm-nm,$(CROSS_COMPILE)nm))
$(call SET_TOOL,OBJCOPY,$(if $(shell command -v llvm-objcopy 2>/dev/null),llvm-objcopy,$(CROSS_COMPILE)objcopy))
$(call SET_TOOL,SIZE,$(if $(shell command -v llvm-size 2>/dev/null),llvm-size,$(CROSS_COMPILE)size))
else ifeq ($(TOOLCHAIN),gcc)
$(call SET_TOOL,CC,$(CROSS_COMPILE)gcc)
$(call SET_TOOL,CXX,$(CROSS_COMPILE)g++)
$(call SET_TOOL,AS,$(CROSS_COMPILE)gcc)
$(call SET_TOOL,LD,$(CROSS_COMPILE)ld)
ifeq ($(ENABLE_LTO),1)
$(call SET_TOOL,AR,$(CROSS_COMPILE)gcc-ar)
$(call SET_TOOL,NM,$(CROSS_COMPILE)gcc-nm)
else
$(call SET_TOOL,AR,$(CROSS_COMPILE)ar)
$(call SET_TOOL,NM,$(CROSS_COMPILE)nm)
endif
$(call SET_TOOL,OBJCOPY,$(CROSS_COMPILE)objcopy)
$(call SET_TOOL,SIZE,$(CROSS_COMPILE)size)
else
$(error Unsupported TOOLCHAIN='$(TOOLCHAIN)'; expected 'gcc' or 'clang')
endif

CSTD   ?= -std=c2x
CXXSTD ?= -std=c++20

COMMON_WARN_FLAGS := -Wall -Wextra -Werror -Werror=nonnull -Wshadow
C_WARN_FLAGS      := $(COMMON_WARN_FLAGS) -Wmissing-prototypes -Wstrict-prototypes
COMMON_OPT_FLAGS  := -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-math-errno -fno-ident
# Recursive so CFG_INC_DIR reflects the finalized SDK cache directory before compilation.
PREFIX_MAP_FLAGS   = -ffile-prefix-map=$(CURDIR)=. -ffile-prefix-map=$(CURDIR)/$(CFG_INC_DIR)=config_include -ffile-prefix-map=$(CFG_INC_DIR)=config_include
AS_PREFIX_MAP      = $(if $(filter clang,$(TOOLCHAIN)),-fdebug-prefix-map=$(CURDIR)=.,-Wa,--debug-prefix-map=$(CURDIR)=.)
ifeq ($(ENABLE_LTO),1)
ifeq ($(TOOLCHAIN),gcc)
LTO_AUTO_OK       := $(if $(strip $(DO_CONFIG_SYNC)),$(shell printf 'int f(void){return 0;}\n' | $(CC) -flto=auto -c -x c - -o /dev/null 2>/dev/null && echo 1),)
LTO_FLAGS         := $(if $(filter 1,$(LTO_AUTO_OK)),-flto=auto,-flto)
else
LTO_FLAGS         := -flto
endif
else
LTO_FLAGS         :=
endif
ifeq ($(TOOLCHAIN),clang)
ifneq ($(findstring ld.lld,$(LD)),)
LLD_ICF_FLAG      := -fuse-ld=lld -Wl,--icf=all
endif
endif

ifeq ($(TOOLCHAIN),gcc)
LIBC_STR_CFLAGS  ?= -fno-tree-loop-distribute-patterns
STACK_USAGE_FLAG := -fstack-usage
else
LIBC_STR_CFLAGS  ?=
STACK_USAGE_FLAG :=
endif

ifeq ($(CPU_ARCH),host)
OPT_LEVEL  ?= -O2
CFLAGS     ?= $(CSTD) $(OPT_LEVEL) -g $(C_WARN_FLAGS) $(COMMON_OPT_FLAGS) $(PREFIX_MAP_FLAGS) $(STACK_USAGE_FLAG) $(LTO_FLAGS)
CXXFLAGS   ?= $(CXXSTD) $(OPT_LEVEL) -g $(COMMON_WARN_FLAGS) -fno-exceptions -fno-rtti -fno-threadsafe-statics $(COMMON_OPT_FLAGS) $(PREFIX_MAP_FLAGS) $(LTO_FLAGS)
ASFLAGS    ?= -x assembler-with-cpp -g $(AS_PREFIX_MAP)
LDFLAGS    ?= -Wl,--gc-sections -Wl,--sort-section=alignment -Wl,-O1 $(LLD_ICF_FLAG) $(PREFIX_MAP_FLAGS) $(LTO_FLAGS)
HAL_CFLAGS ?= $(CSTD) $(OPT_LEVEL) -g $(C_WARN_FLAGS) -D_GNU_SOURCE $(COMMON_OPT_FLAGS) $(PREFIX_MAP_FLAGS) $(STACK_USAGE_FLAG) $(LTO_FLAGS)
else
OPT_LEVEL  ?= -Os
CFLAGS     ?= $(CSTD) $(ARCH_CPU_FLAGS) $(OPT_LEVEL) -g -ffreestanding $(C_WARN_FLAGS) $(COMMON_OPT_FLAGS) $(PREFIX_MAP_FLAGS) $(STACK_USAGE_FLAG) $(LTO_FLAGS)
CXXFLAGS   ?= $(CXXSTD) $(ARCH_CPU_FLAGS) $(OPT_LEVEL) -g -ffreestanding $(COMMON_WARN_FLAGS) -fno-exceptions -fno-rtti -fno-threadsafe-statics $(COMMON_OPT_FLAGS) $(PREFIX_MAP_FLAGS) $(LTO_FLAGS)
ASFLAGS    ?= -x assembler-with-cpp $(ARCH_CPU_FLAGS) -g $(AS_PREFIX_MAP)
LDFLAGS    ?= $(ARCH_CPU_FLAGS) -nostdlib -Wl,--gc-sections -Wl,--sort-section=alignment -Wl,-O1 $(LLD_ICF_FLAG) $(PREFIX_MAP_FLAGS) $(LTO_FLAGS)
ifeq ($(TOOLCHAIN),clang)
LDLIBS     ?= $(if $(strip $(DO_CONFIG_SYNC)),$(shell $(CROSS_COMPILE)gcc $(ARCH_CPU_FLAGS) -print-libgcc-file-name 2>/dev/null),)
else
LDLIBS     ?= -lgcc
endif
HAL_CFLAGS ?= $(CFLAGS)
endif

ifneq ($(strip $(DO_CONFIG_SYNC)),)
CC_VERSION  := $(shell $(CC) -dumpfullversion -dumpversion)
CXX_VERSION := $(if $(strip $(APPS)$(APP_DIR)$(filter sdk check-sdk check-reproducible,$(MAKECMDGOALS))),$(shell $(CXX) -dumpfullversion -dumpversion),)
else
CC_VERSION  :=
CXX_VERSION :=
endif
