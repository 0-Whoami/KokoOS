CPU_ARCH       := host
CROSS_COMPILE  ?=
LLVM_TRIPLE    ?=
ARCH_CPU_FLAGS :=
LDSCRIPT       := boards/host/sections.ld
OUT_BIN        := $(BUILD_DIR)/os$(HOST_EXE_EXT)

include boards/common/toolchain.mk

TARGET_HOST        := 1
TARGET_ARMV7EM     := 0
COUNTER_HZ         ?= 1000000ULL
MAX_TASKS          ?= 32
MAX_PRIORITIES     ?= 32
DEFAULT_STACK_SIZE ?= 65536u
IDLE_STACK_SIZE    ?= 8192u
PRINTF_BUF_SIZE    ?= 256
ENABLE_PRINTF_64   ?= 1
HAS_FPU            ?= 0
HAS_MPU            ?= 0
HAS_DMA            ?= 0
HAS_DSP            ?= 0
HAS_CRC            ?= 0
KERNEL_IRQ_PRIO    ?= 0x80u
