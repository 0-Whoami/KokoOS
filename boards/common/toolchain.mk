# Shared cross-toolchain configuration for KokoOS (GCC and Clang/LLVM).
# Boards set CPU_ARCH, ARCH_CPU_FLAGS, CROSS_COMPILE, and LLVM_TRIPLE before
# including this file, or override TOOLCHAIN=clang / CROSS_COMPILE=... on make.

TOOLCHAIN ?= gcc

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
$(call SET_TOOL,AR,$(CROSS_COMPILE)ar)
$(call SET_TOOL,NM,$(CROSS_COMPILE)nm)
$(call SET_TOOL,OBJCOPY,$(CROSS_COMPILE)objcopy)
$(call SET_TOOL,SIZE,$(CROSS_COMPILE)size)
else
$(error Unsupported TOOLCHAIN='$(TOOLCHAIN)'; expected 'gcc' or 'clang')
endif

CSTD   ?= -std=c2x
CXXSTD ?= -std=c++2b

ifeq ($(CPU_ARCH),host)
CFLAGS     ?= $(CSTD) -O2 -g -Wall -Wextra -Werror -ffunction-sections -fdata-sections
CXXFLAGS   ?= $(CXXSTD) -O2 -g -Wall -Wextra -Werror -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections
ASFLAGS    ?= -x assembler-with-cpp -g
LDFLAGS    ?= -Wl,--gc-sections
HAL_CFLAGS ?= $(CSTD) -O2 -g -Wall -Wextra -Werror -D_GNU_SOURCE
else
CFLAGS     ?= $(CSTD) $(ARCH_CPU_FLAGS) -Os -g -ffreestanding -Wall -Wextra -Werror -ffunction-sections -fdata-sections
CXXFLAGS   ?= $(CXXSTD) $(ARCH_CPU_FLAGS) -Os -g -ffreestanding -fno-exceptions -fno-rtti -Wall -Wextra -Werror -ffunction-sections -fdata-sections
ASFLAGS    ?= -x assembler-with-cpp $(ARCH_CPU_FLAGS) -g
LDFLAGS    ?= -nostdlib -Wl,--gc-sections
HAL_CFLAGS ?= $(CFLAGS)
endif
