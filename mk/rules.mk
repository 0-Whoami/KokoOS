# Non-recursive root compilation, kernel archive, app sub-builds, and firmware link.

POSIX_INC_FLAG   := $(if $(filter 1,$(ENABLE_POSIX)),-I$(CURDIR)/include/posix,)
PUB_INC_FLAGS    := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/include $(POSIX_INC_FLAG)
OS_INC_FLAGS     := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/kernel/include -I$(CURDIR)/include $(POSIX_INC_FLAG)
KERNEL_INC_FLAGS := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/kernel/include

KERNEL_C_CORE_OBJS := $(patsubst kernel/%.c,$(KERNEL_DIR)/obj/%.o,$(KERNEL_C_CORE_SRCS))
KERNEL_ARCH_C_OBJS := $(patsubst kernel/%.c,$(KERNEL_DIR)/obj/%.o,$(KERNEL_ARCH_C_SRCS))
KERNEL_ARCH_S_OBJS := $(patsubst kernel/%.S,$(KERNEL_DIR)/obj/%.o,$(KERNEL_ARCH_S_SRCS))
KERNEL_MOD_OBJS    := $(patsubst kernel/%.c,$(KERNEL_DIR)/obj/%.o,$(KERNEL_MOD_SRCS))
KERNEL_OBJS        := $(KERNEL_C_CORE_OBJS) $(KERNEL_ARCH_C_OBJS) $(KERNEL_ARCH_S_OBJS) $(KERNEL_MOD_OBJS)
KERNEL_DEPS        := $(KERNEL_OBJS:.o=.d)

COMP_OBJS   := $(patsubst %,$(OBJ_DIR)/%.o,$(basename $(COMP_C_SRCS)))
DEPS        := $(COMP_OBJS:.o=.d) $(KERNEL_DEPS)
APP_OBJECTS := $(foreach a,$(APPS),$(BUILD_DIR)/apps/$(a)/app_$(a).o)

$(KERNEL_ARCH_C_OBJS): $(KERNEL_DIR)/obj/%.o: kernel/%.c $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(HAL_CFLAGS) $(KERNEL_INC_FLAGS) -MMD -MP -c $< -o $@

$(filter-out $(KERNEL_ARCH_C_OBJS),$(KERNEL_C_CORE_OBJS) $(KERNEL_MOD_OBJS)): $(KERNEL_DIR)/obj/%.o: kernel/%.c $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) $(KERNEL_INC_FLAGS) -MMD -MP -c $< -o $@

$(KERNEL_ARCH_S_OBJS): $(KERNEL_DIR)/obj/%.o: kernel/%.S $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  AS  $<"
	@$(AS) $(ASFLAGS) $(KERNEL_INC_FLAGS) -MMD -MP -c $< -o $@

$(KERNEL_LIB): $(KERNEL_OBJS)
	@$(call MKDIR_P,$(dir $@))
	@rm -f $@
	@$(AR) rcs $@ $^

$(OBJ_DIR)/boards/%: EXTRA_INC := $(OS_INC_FLAGS)
$(OBJ_DIR)/os/%: EXTRA_INC := $(OS_INC_FLAGS)
$(OBJ_DIR)/drivers/%: EXTRA_INC := $(PUB_INC_FLAGS)
$(OBJ_DIR)/fs/%: EXTRA_INC := $(PUB_INC_FLAGS)
$(OBJ_DIR)/lib/%: EXTRA_INC := $(PUB_INC_FLAGS)

$(OBJ_DIR)/drivers/tty_host.o: drivers/tty_host.c $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(HAL_CFLAGS) -I$(CURDIR)/$(CFG_INC_DIR) -MMD -MP -c $< -o $@

$(OBJ_DIR)/lib/libc/string.o: lib/libc/string.c $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) $(LIBC_STR_CFLAGS) $(PUB_INC_FLAGS) -MMD -MP -c $< -o $@

$(filter-out $(OBJ_DIR)/drivers/tty_host.o $(OBJ_DIR)/lib/libc/string.o,$(COMP_OBJS)): $(OBJ_DIR)/%.o: %.c $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) $(EXTRA_INC) -MMD -MP -c $< -o $@

components-build: $(KERNEL_LIB) $(COMP_OBJS)

define APP_RULE
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_CC       := $(CC)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_CXX      := $(CXX)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_AS       := $(AS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_LD       := $(LD)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_CFLAGS   := $(CFLAGS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_CXXFLAGS := $(CXXFLAGS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_ASFLAGS  := $(ASFLAGS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export SDK_FLAGS       := $(PUB_INC_FLAGS) $(if $(filter sync,$(KERNEL_MODULES)),-I$(CURDIR)/kernel/include,)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_OUT         := $(CURDIR)/$(BUILD_DIR)/apps/$(1)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_OBJECT      := $(CURDIR)/$(BUILD_DIR)/apps/$(1)/app_$(1).o
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_NAME        := $(1)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_CFLAGS      := $(if $(filter example,$(1)),$(if $(filter 1,$(EXAMPLE_BENCHMARK)),-DEXAMPLE_BENCHMARK=1,$(if $(filter 1,$(EXAMPLE_TESTS)),-DEXAMPLE_TESTS=1,)),)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig $(wildcard include/*.h) $(wildcard apps/$(1)/Makefile apps/$(1)/src/*.c apps/$(1)/src/*.cpp apps/$(1)/src/*.h apps/$(1)/src/*.S apps/$(1)/tests/*.c apps/$(1)/tests/*.cpp apps/$(1)/benchmark/*.c apps/$(1)/benchmark/*.h apps/$(1)/benchmark/ports/kokoos/*.c)
	@$(call MKDIR_P,$$(dir $$@))
	@echo "  APP  $(1)"
	@+$(MAKE) --no-print-directory -C apps/$(1)
endef
$(foreach a,$(APPS),$(eval $(call APP_RULE,$(a))))

apps-build: $(APP_OBJECTS)

$(OUT_BIN): $(BUILD_DIR)/.build.sig $(COMP_OBJS) $(APP_OBJECTS) $(KERNEL_LIB) $(if $(LDSCRIPT),$(LDSCRIPT),)
	@echo "  LD  $@"
	@$(CC) $(LDFLAGS) $(if $(LDSCRIPT),-T$(LDSCRIPT),) $(COMP_OBJS) $(APP_OBJECTS) $(KERNEL_LIB) $(LDLIBS) -o $@
ifneq ($(CPU_ARCH),host)
	@$(OBJCOPY) -O binary $@ $(BUILD_DIR)/os.bin
endif

-include $(DEPS)
