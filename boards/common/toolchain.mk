# Shared cross-toolchain configuration for KokoOS (GCC and Clang/LLVM).
# Boards set CPU_ARCH, ARCH_CPU_FLAGS, CROSS_COMPILE, and LLVM_TRIPLE before
# including this file, or override TOOLCHAIN=clang / CROSS_COMPILE=... on make.

TOOLCHAIN  ?= gcc
ENABLE_LTO ?= 0

# Override GNU Make's built-in defaults (CC=cc, CXX=g++, AS=as, AR=ar) unless
# explicitly provided via command line or environment.
SET_TOOL = $(if $(filter command line environment,$(origin $(1))),,$(eval $(1) := $(2)))

ifeq ($(TOOLCHAIN),clang)
LLVM_TARGET_FLAG := $(if $(LLVM_TRIPLE),--target=$(LLVM_TRIPLE),)
$(call SET_TOOL,CC,clang $(LLVM_TARGET_FLAG))
$(call SET_TOOL,CXX,clang++ $(LLVM_TARGET_FLAG))
$(call SET_TOOL,AS,clang $(LLVM_TARGET_FLAG))
$(call SET_TOOL,AR,llvm-ar)
$(call SET_TOOL,NM,llvm-nm)
$(call SET_TOOL,OBJCOPY,llvm-objcopy)
$(call SET_TOOL,SIZE,llvm-size)
else ifeq ($(TOOLCHAIN),gcc)
$(call SET_TOOL,CC,$(CROSS_COMPILE)gcc)
$(call SET_TOOL,CXX,$(CROSS_COMPILE)g++)
$(call SET_TOOL,AS,$(CROSS_COMPILE)gcc)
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
CXXSTD ?= -std=c++2b

COMMON_OPT_FLAGS := -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-math-errno
LTO_FLAGS        := $(if $(filter 1,$(ENABLE_LTO)),-flto,)
ifeq ($(TOOLCHAIN),gcc)
LIBC_STR_CFLAGS  ?= -fno-tree-loop-distribute-patterns
else
LIBC_STR_CFLAGS  ?=
endif

ifeq ($(CPU_ARCH),host)
OPT_LEVEL  ?= -O2
CFLAGS     ?= $(CSTD) $(OPT_LEVEL) -g -Wall -Wextra -Werror $(COMMON_OPT_FLAGS) $(LTO_FLAGS)
CXXFLAGS   ?= $(CXXSTD) $(OPT_LEVEL) -g -Wall -Wextra -Werror -fno-exceptions -fno-rtti -fno-threadsafe-statics $(COMMON_OPT_FLAGS) $(LTO_FLAGS)
ASFLAGS    ?= -x assembler-with-cpp -g
LDFLAGS    ?= -Wl,--gc-sections -Wl,--sort-section=alignment -Wl,-O1 $(LTO_FLAGS)
HAL_CFLAGS ?= $(CSTD) $(OPT_LEVEL) -g -Wall -Wextra -Werror -D_GNU_SOURCE $(COMMON_OPT_FLAGS) $(LTO_FLAGS)
else
OPT_LEVEL  ?= -Os
CFLAGS     ?= $(CSTD) $(ARCH_CPU_FLAGS) $(OPT_LEVEL) -g -ffreestanding -Wall -Wextra -Werror $(COMMON_OPT_FLAGS) $(LTO_FLAGS)
CXXFLAGS   ?= $(CXXSTD) $(ARCH_CPU_FLAGS) $(OPT_LEVEL) -g -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics -Wall -Wextra -Werror $(COMMON_OPT_FLAGS) $(LTO_FLAGS)
ASFLAGS    ?= -x assembler-with-cpp $(ARCH_CPU_FLAGS) -g
LDFLAGS    ?= $(ARCH_CPU_FLAGS) -nostdlib -Wl,--gc-sections -Wl,--sort-section=alignment -Wl,-O1 $(LTO_FLAGS) -lgcc
HAL_CFLAGS ?= $(CFLAGS)
endif
