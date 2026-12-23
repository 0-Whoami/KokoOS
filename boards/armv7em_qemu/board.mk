CPU_ARCH       := arm/armv7em
CROSS_COMPILE  ?= arm-none-eabi-
HAS_FPU        ?= 0
ifeq ($(HAS_FPU),1)
LLVM_TRIPLE    ?= armv7em-none-eabihf
ARCH_CPU_FLAGS := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
else ifeq ($(HAS_FPU),0)
LLVM_TRIPLE    ?= armv7em-none-eabi
ARCH_CPU_FLAGS := -mcpu=cortex-m4 -mthumb -mfloat-abi=soft
else
$(error Invalid HAS_FPU='$(HAS_FPU)'; valid: 0 1)
endif
LDSCRIPT       := boards/armv7em_qemu/link.ld
OUT_BIN        := $(BUILD_DIR)/os.elf

BOARD_CORE_SRCS  := boards/armv7em_qemu/src/startup.c
BOARD_TIMER_SRCS := boards/armv7em_qemu/src/timer.c
BOARD_INC_DIR    := boards/armv7em_qemu/include

TARGET_ARMV7EM     := 1
TARGET_ARMV6M      := 0
BOARD_HW           := uart timer
COUNTER_HZ         ?= 25000000ULL
COUNTER_BITS       ?= 32
MAX_TASKS          ?= 16
MAX_PRIORITIES     ?= 32
DEFAULT_STACK_SIZE ?= 2048u
IDLE_STACK_SIZE    ?= 512u
PRINTF_BUF_SIZE    ?= 64
ENABLE_PRINTF_64   ?= 0
HAS_MPU            ?= 0
KERNEL_IRQ_PRIO    ?= 0x80

BOARD_KEYS := \
	COUNTER_HZ COUNTER_BITS MAX_TASKS MAX_PRIORITIES \
	DEFAULT_STACK_SIZE IDLE_STACK_SIZE HAS_FPU HAS_MPU KERNEL_IRQ_PRIO
