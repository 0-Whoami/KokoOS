CPU_ARCH       := arm/armv6m
CROSS_COMPILE  ?= arm-none-eabi-
ARM_CPU        ?= cortex-m0
VALID_ARM_CPUS := cortex-m0 cortex-m0plus
ifeq ($(filter $(ARM_CPU),$(VALID_ARM_CPUS)),)
$(error Invalid ARM_CPU='$(ARM_CPU)'; valid: $(VALID_ARM_CPUS))
endif
LLVM_TRIPLE    ?= armv6m-none-eabi
ARCH_CPU_FLAGS := -mcpu=$(ARM_CPU) -mthumb -mfloat-abi=soft
LDSCRIPT       := boards/armv6m_qemu/link.ld
OUT_BIN        := $(BUILD_DIR)/os.elf

BOARD_CORE_SRCS  := boards/armv6m_qemu/src/startup.c
BOARD_TIMER_SRCS := boards/armv6m_qemu/src/timer.c
BOARD_INC_DIR    := boards/armv6m_qemu/include

TARGET_ARMV7EM     := 0
TARGET_ARMV6M      := 1
HAS_FPU            := 0
HAS_MPU            ?= 0
BOARD_HW           := uart timer
COUNTER_HZ         ?= 25000000ULL
COUNTER_BITS       ?= 32
MAX_TASKS          ?= 16
MAX_PRIORITIES     ?= 32
DEFAULT_STACK_SIZE ?= 2048u
IDLE_STACK_SIZE    ?= 512u
PRINTF_BUF_SIZE    ?= 64
ENABLE_PRINTF_64   ?= 0
KERNEL_IRQ_PRIO    ?= 0x80

BOARD_KEYS := \
	COUNTER_HZ COUNTER_BITS MAX_TASKS MAX_PRIORITIES \
	DEFAULT_STACK_SIZE IDLE_STACK_SIZE HAS_FPU HAS_MPU KERNEL_IRQ_PRIO
