CPU_ARCH := arm/armv7em

CC       := arm-none-eabi-gcc
CXX      := arm-none-eabi-g++
AS       := arm-none-eabi-gcc
AR       := arm-none-eabi-ar
OBJCOPY  := arm-none-eabi-objcopy
LDSCRIPT := boards/armv7em_qemu/memory.ld
OUT_BIN  := $(BUILD_DIR)/os.elf

CFLAGS     := -std=c2x -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -Os -g -ffreestanding -Wall -Wextra -Werror -ffunction-sections -fdata-sections
CXXFLAGS   := -std=c++2b -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -Os -g -ffreestanding -fno-exceptions -fno-rtti -Wall -Wextra -Werror -ffunction-sections -fdata-sections
ASFLAGS    := -x assembler-with-cpp -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -g
LDFLAGS    := -nostdlib -Wl,--gc-sections
HAL_CFLAGS := $(CFLAGS)

TARGET_HOST             ?= 0
TARGET_ARMV7EM          ?= 1
TICK_HZ                 ?= 1000
MAX_TASKS               ?= 16
MAX_PRIORITIES          ?= 32
MAX_FILES               ?= 16
DEFAULT_STACK_SIZE      ?= 2048
SCHED_ROUND_ROBIN       ?= 1
MUTEX_PRIORITY_INHERIT  ?= 1
ENABLE_APP_HOOKS        ?= 1
ENABLE_SLEEP_HOOKS      ?= 1
ENABLE_EVENTS           ?= 1
HAS_FPU                 ?= 1
HAS_DMA                 ?= 0
HAS_DSP                 ?= 1
HAS_CRC                 ?= 0
