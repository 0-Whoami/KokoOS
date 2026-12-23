TARGET          ?= host
BUILD           ?= debug
TOOLCHAIN       ?= gcc
APPS            ?=
APP_DIR         ?=
KERNEL_MODULES  ?=
OS_SERVICES     ?=
DRIVERS         ?=
FILESYSTEMS     ?=
LIBS            ?=

ifeq ($(ARCH),arm)
TARGET := armv7em_qemu
endif

HOST_EXE_EXT :=
MKDIR_P      = mkdir -p $(1)
RM_RF        = rm -rf $(1)
CMP_UPDATE   = cmp -s $(1) $(2) || mv $(1) $(2); rm -f $(1)
RUN_CMD      = ./$(1)

BUILD_DIR    := build/$(TARGET)/$(TOOLCHAIN)/$(BUILD)
OS_BUILD_DIR := $(BUILD_DIR)
CFG_INC_DIR  := $(OS_BUILD_DIR)/config_include
OBJ_DIR      := $(OS_BUILD_DIR)/obj
KERNEL_DIR   := $(OS_BUILD_DIR)/kernel
KERNEL_LIB   := $(KERNEL_DIR)/libkernel.a
OUT_DIR      ?= $(BUILD_DIR)
APP_OUT_BASE := $(OUT_DIR)

.DEFAULT_GOAL := all
.PHONY: all firmware components-build apps-build components-list apps-list apps-fetch \
	sdk check-sdk check-config check-apps check-map check-reproducible check-docs \
	check-boundaries test test-qemu test-qemu-m0 run qemu qemu-debug size docs web clean rebuild FORCE

include mk/select.mk
include mk/config.mk
include mk/rules.mk
include mk/sdk.mk
include mk/check.mk
include mk/extra.mk

all: firmware
firmware: $(OUT_BIN)
FORCE:
