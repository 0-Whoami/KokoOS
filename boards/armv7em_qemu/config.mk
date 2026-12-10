CPU_ARCH       := arm/armv7em
CROSS_COMPILE  ?= arm-none-eabi-
LLVM_TRIPLE    ?= armv7em-none-eabihf
ARCH_CPU_FLAGS := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
LDSCRIPT       := boards/armv7em_qemu/memory.ld
OUT_BIN        := $(BUILD_DIR)/os.elf

include boards/common/toolchain.mk

TARGET_HOST             ?= 0
TARGET_ARMV7EM          ?= 1
TICK_HZ                 ?= 1000
MAX_TASKS               ?= 16
MAX_DYNAMIC_TASKS       ?= 4
MAX_PRIORITIES          ?= 32
MAX_FILES               ?= 16
DEFAULT_STACK_SIZE      ?= 2048
IDLE_STACK_SIZE         ?= 512
SCHED_ROUND_ROBIN       ?= 1
MUTEX_PRIORITY_INHERIT  ?= 1
ENABLE_APP_HOOKS        ?= 1
ENABLE_SLEEP_HOOKS      ?= 1
ENABLE_EVENTS           ?= 1
ENABLE_PRINTF_64        ?= 0
ENABLE_TASK_JOIN        ?= 1
ENABLE_TASK_ERRNO       ?= 1
ENABLE_CONDVAR          ?= 1
ENABLE_STACK_GUARD      ?= 0
MAX_SPAWN_SLOTS         ?= 4
SCHED_RR_TICKS          ?= 1
CRC32_FAST              ?= 0
PRINTF_BUF_SIZE         ?= 64
ENABLE_FD_ACCESS_CHECK  ?= 0
HAS_FPU                 ?= 1
HAS_MPU                 ?= 0
HAS_DMA                 ?= 0
HAS_DSP                 ?= 1
HAS_CRC                 ?= 0
KERNEL_IRQ_PRIO         ?= 0x80
