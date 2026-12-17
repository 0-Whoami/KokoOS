CPU_ARCH       := arm/armv7em
CROSS_COMPILE  ?= arm-none-eabi-
LLVM_TRIPLE    ?= armv7em-none-eabihf
ARCH_CPU_FLAGS := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
LDSCRIPT       := boards/armv7em_qemu/memory.ld
OUT_BIN        := $(BUILD_DIR)/os.elf

BOARD_CORE_SRCS  := boards/armv7em_qemu/startup.c
BOARD_TIMER_SRCS := boards/armv7em_qemu/timer.c

TARGET_HOST        := 0
TARGET_ARMV7EM     := 1
COUNTER_HZ         ?= 25000000ULL
MAX_TASKS          ?= 16
MAX_PRIORITIES     ?= 32
DEFAULT_STACK_SIZE ?= 2048u
IDLE_STACK_SIZE    ?= 512u
PRINTF_BUF_SIZE    ?= 64
ENABLE_PRINTF_64   ?= 0
HAS_FPU            ?= 1
HAS_MPU            ?= 0
HAS_DMA            ?= 0
HAS_DSP            ?= 1
HAS_CRC            ?= 0
KERNEL_IRQ_PRIO    ?= 0x80u

BOARD_KEYS := \
	COUNTER_HZ MAX_TASKS MAX_PRIORITIES DEFAULT_STACK_SIZE IDLE_STACK_SIZE \
	HAS_FPU HAS_MPU HAS_DMA HAS_DSP HAS_CRC KERNEL_IRQ_PRIO
