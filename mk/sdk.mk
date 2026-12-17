# SDK packaging, standalone consumer verification, and reproducible tarball checks.

SDK_VERSION   ?= dev
SDK_NAME      := kokoos-sdk-$(SDK_VERSION)-$(TARGET)
SDK_ROOT_DIR  := $(BUILD_DIR)/sdk
SDK_STAGE     := $(SDK_ROOT_DIR)/$(SDK_NAME)
SDK_ARCHIVE   := $(BUILD_DIR)/$(SDK_NAME).tar.gz
SDK_SHA       := $(SDK_ARCHIVE).sha256
SDK_OS_LIB    := $(BUILD_DIR)/libos.a
SDK_LDS_NAME  := $(if $(LDSCRIPT),$(notdir $(LDSCRIPT)),)
SDK_DOC_FILES := $(if $(filter sdk check-sdk check-reproducible,$(MAKECMDGOALS)),$(shell find docs -type f),)

SDK_LIBC_CPPFLAG  := $(if $(filter-out host,$(CPU_ARCH)),$(if $(filter 1,$(ENABLE_LIBC)), -isystem $$(SDK_ROOT)/include/libc,),)
SDK_POSIX_CPPFLAG := $(if $(filter 1,$(ENABLE_POSIX)), -isystem $$(SDK_ROOT)/include/posix,)

$(SDK_OS_LIB): $(BUILD_DIR)/.build.sig $(COMP_OBJS)
	@$(call MKDIR_P,$(dir $@))
	@rm -f $@
	@$(AR) rcs $@ $(COMP_OBJS)

$(SDK_ARCHIVE): $(BUILD_DIR)/.build.sig $(SDK_OS_LIB) $(KERNEL_LIB) $(CFG_INC_DIR)/config.h $(LDS_FILES) $(wildcard os/include/os/*.h os/include/os/*.hpp kernel/include/kernel/*.h lib/libc/include/*.h lib/posix/include/*.h) $(SDK_DOC_FILES)
	@rm -rf $(SDK_STAGE)
	@$(call MKDIR_P,$(SDK_STAGE)/include/kernel $(SDK_STAGE)/include/os $(SDK_STAGE)/config_include $(SDK_STAGE)/lib $(SDK_STAGE)/ld)
	@cp kernel/include/kernel/*.h $(SDK_STAGE)/include/kernel/
	@cp os/include/os/*.h $(SDK_STAGE)/include/os/
	@cp os/include/os/*.hpp $(SDK_STAGE)/include/os/
	@if [ "$(ENABLE_LIBC)" = "1" ]; then \
		mkdir -p $(SDK_STAGE)/include/libc && cp lib/libc/include/*.h $(SDK_STAGE)/include/libc/; \
	fi
	@if [ "$(ENABLE_POSIX)" = "1" ]; then \
		mkdir -p $(SDK_STAGE)/include/posix && cp lib/posix/include/*.h $(SDK_STAGE)/include/posix/; \
	fi
	@cp -R docs $(SDK_STAGE)/
	@cp $(CFG_INC_DIR)/config.h $(SDK_STAGE)/config_include/config.h
	@cp $(SDK_OS_LIB) $(SDK_STAGE)/lib/libos.a
	@cp $(KERNEL_LIB) $(SDK_STAGE)/lib/libkernel.a
	@if [ -n "$(LDSCRIPT)" ]; then \
		cp $(LDSCRIPT) $(SDK_STAGE)/ld/$(SDK_LDS_NAME) && \
		cp boards/common/sections_ro.ld boards/common/sections_bss.ld $(SDK_STAGE)/ld/; \
	fi
	@{ \
		printf '# Auto-generated KokoOS SDK contract (TARGET=%s BUILD=%s)\n' '$(TARGET)' '$(BUILD)'; \
		printf 'SDK_CC       := %s\n' '$(CC)'; \
		printf 'SDK_CXX      := %s\n' '$(CXX)'; \
		printf 'SDK_CFLAGS   := %s\n' '$(CFLAGS)'; \
		printf 'SDK_CXXFLAGS := %s\n' '$(CXXFLAGS)'; \
		printf 'SDK_LDFLAGS  := %s%s\n' '$(LDFLAGS)' '$(if $(LDSCRIPT), -L$$(SDK_ROOT)/ld,)'; \
		printf 'SDK_CPPFLAGS := -I$$(SDK_ROOT)/config_include -I$$(SDK_ROOT)/include%s%s\n' '$(SDK_LIBC_CPPFLAG)' '$(SDK_POSIX_CPPFLAG)'; \
		printf 'SDK_LIBS     := -Wl,--whole-archive $$(SDK_ROOT)/lib/libos.a -Wl,--no-whole-archive $$(SDK_ROOT)/lib/libkernel.a %s\n' '$(LDLIBS)'; \
		if [ -n "$(SDK_LDS_NAME)" ]; then \
			printf 'SDK_LDSCRIPT := $$(SDK_ROOT)/ld/%s\n' '$(SDK_LDS_NAME)'; \
		else \
			printf 'SDK_LDSCRIPT :=\n'; \
		fi; \
		printf 'SDK_EXE_EXT  := %s\n' '$(if $(filter host,$(CPU_ARCH)),$(HOST_EXE_EXT),.elf)'; \
	} > $(SDK_STAGE)/kokoos-sdk.mk
	@{ \
		source_clean=no; \
		if [ -z "$$(git status --porcelain 2>/dev/null)" ]; then source_clean=yes; fi; \
		api_sha256=$$(cd $(SDK_STAGE) && find include -type f \( -name '*.h' -o -name '*.hpp' \) -print0 | sort -z | xargs -0 sha256sum | sha256sum | cut -d' ' -f1); \
		compiler_version=$$($(CC) --version | sed -n '1p'); \
		printf 'sdk_version=%s\n' '$(SDK_VERSION)'; \
		printf 'os_commit=%s\n' "$$(git rev-parse HEAD 2>/dev/null || echo unknown)"; \
		printf 'source_clean=%s\n' "$$source_clean"; \
		printf 'target=%s\n' '$(TARGET)'; \
		printf 'build=%s\n' '$(BUILD)'; \
		printf 'toolchain=%s\n' '$(TOOLCHAIN)'; \
		printf 'compiler_version=%s\n' "$$compiler_version"; \
		printf 'api_sha256=%s\n' "$$api_sha256"; \
		printf 'config_sig=%s\n' '$(CONFIG_SIG)'; \
	} > $(SDK_STAGE)/sdk-info.txt
	@rm -f $(SDK_ARCHIVE) $(SDK_SHA)
	@tar --sort=name --mtime='@0' --owner=0 --group=0 --numeric-owner -cf - -C $(SDK_ROOT_DIR) $(SDK_NAME) | gzip -n > $(SDK_ARCHIVE)
	@(cd $(BUILD_DIR) && sha256sum $(SDK_NAME).tar.gz > $(SDK_NAME).tar.gz.sha256)
	@echo "  SDK $(SDK_ARCHIVE)"

sdk: $(SDK_ARCHIVE)

check-sdk: $(SDK_ARCHIVE)
	@(cd $(BUILD_DIR) && sha256sum -c $(SDK_NAME).tar.gz.sha256)
	@+set -eu; \
	tmp=$$(mktemp -d "$${TMPDIR:-/tmp}/kokoos-sdk-check.XXXXXX"); \
	trap 'rm -rf "$$tmp"' EXIT; \
	tar -xzf "$(abspath $(SDK_ARCHIVE))" -C "$$tmp"; \
	test ! -d "$$tmp/$(SDK_NAME)/include/kernel/internal"; \
	for header in kernel/include/kernel/*.h; do \
		[ -f "$$header" ] || continue; \
		name=$$(basename "$$header"); \
		cmp -s "$$header" "$$tmp/$(SDK_NAME)/include/kernel/$$name" || { printf 'SDK kernel header mismatch or omission: %s\n' "$$header" >&2; exit 1; }; \
	done; \
	for header in os/include/os/*.h os/include/os/*.hpp; do \
		[ -f "$$header" ] || continue; \
		name=$$(basename "$$header"); \
		cmp -s "$$header" "$$tmp/$(SDK_NAME)/include/os/$$name" || { printf 'SDK os header mismatch or omission: %s\n' "$$header" >&2; exit 1; }; \
	done; \
	if [ "$(ENABLE_LIBC)" = 1 ]; then \
		for header in lib/libc/include/*.h; do \
			[ -f "$$header" ] || continue; \
			name=$$(basename "$$header"); \
			cmp -s "$$header" "$$tmp/$(SDK_NAME)/include/libc/$$name" || { printf 'SDK libc header mismatch or omission: %s\n' "$$header" >&2; exit 1; }; \
		done; \
	else \
		test ! -d "$$tmp/$(SDK_NAME)/include/libc"; \
	fi; \
	if [ "$(ENABLE_POSIX)" = 1 ]; then \
		for header in lib/posix/include/*.h; do \
			[ -f "$$header" ] || continue; \
			name=$$(basename "$$header"); \
			cmp -s "$$header" "$$tmp/$(SDK_NAME)/include/posix/$$name" || { printf 'SDK posix header mismatch or omission: %s\n' "$$header" >&2; exit 1; }; \
		done; \
	else \
		test ! -d "$$tmp/$(SDK_NAME)/include/posix"; \
	fi; \
	cp -R "$(CURDIR)/tests/sdk-consumer" "$$tmp/consumer"; \
	$(MAKE) --no-print-directory -C "$$tmp/consumer" \
		SDK_ROOT="$$tmp/$(SDK_NAME)" OUT_DIR="$$tmp/consumer-build" all; \
	test -s "$$tmp/consumer-build/sdk_consumer$(if $(filter host,$(CPU_ARCH)),$(HOST_EXE_EXT),.elf)"
	@echo "  SDK VERIFIED ($(SDK_NAME))"

check-reproducible:
	@+set -eu; \
	if [ -n "$$(git status --porcelain)" ]; then \
		printf 'check-reproducible requires a clean Git checkout\n' >&2; exit 1; \
	fi; \
	tmp=$$(mktemp -d "$${TMPDIR:-/tmp}/kokoos-repro.XXXXXX"); \
	trap 'rm -rf "$$tmp"' EXIT; \
	commit=$$(git rev-parse HEAD); \
	checkout="$$tmp/checkout"; \
	for n in 1 2; do \
		rm -rf "$$checkout"; \
		git clone --quiet --no-hardlinks --no-checkout "$(CURDIR)" "$$checkout"; \
		git -C "$$checkout" checkout --quiet --detach "$$commit"; \
		git -C "$$checkout" -c protocol.file.allow=always -c submodule.kernel.url="$(CURDIR)/kernel" submodule update --init -- kernel; \
		$(MAKE) --no-print-directory -C "$$checkout" sdk \
			TARGET="$(TARGET)" BUILD="$(BUILD)" TOOLCHAIN="$(TOOLCHAIN)" ENABLE_LTO="$(ENABLE_LTO)" \
			SDK_VERSION="$(SDK_VERSION)" APPS="$(APPS)" KERNEL_MODULES="$(KERNEL_MODULES)" \
			OS_SERVICES="$(OS_SERVICES)" DRIVERS="$(DRIVERS)" FILESYSTEMS="$(FILESYSTEMS)" LIBS="$(LIBS)" \
			COUNTER_HZ="$(COUNTER_HZ)" COUNTER_BITS="$(COUNTER_BITS)" MAX_TASKS="$(MAX_TASKS)" \
			MAX_PRIORITIES="$(MAX_PRIORITIES)" DEFAULT_STACK_SIZE="$(DEFAULT_STACK_SIZE)" \
			IDLE_STACK_SIZE="$(IDLE_STACK_SIZE)" MAX_DYNAMIC_TASKS="$(MAX_DYNAMIC_TASKS)" \
			MAX_SPAWN_SLOTS="$(MAX_SPAWN_SLOTS)" MAX_FILES="$(MAX_FILES)" \
			RR_SLICE_US="$(RR_SLICE_US)" PRINTF_BUF_SIZE="$(PRINTF_BUF_SIZE)" \
			ENABLE_PRINTF_64="$(ENABLE_PRINTF_64)" HAS_FPU="$(HAS_FPU)" \
			HAS_MPU="$(HAS_MPU)" KERNEL_IRQ_PRIO="$(KERNEL_IRQ_PRIO)" \
			CROSS_COMPILE="$(CROSS_COMPILE)" LLVM_TRIPLE="$(LLVM_TRIPLE)" CC="$(CC)" CXX="$(CXX)" \
			AS="$(AS)" LD="$(LD)" AR="$(AR)" NM="$(NM)" OBJCOPY="$(OBJCOPY)" SIZE="$(SIZE)" \
			CSTD="$(CSTD)" CXXSTD="$(CXXSTD)" OPT_LEVEL="$(OPT_LEVEL)" CFLAGS="$(CFLAGS)" \
			CXXFLAGS="$(CXXFLAGS)" ASFLAGS="$(ASFLAGS)" LDFLAGS="$(LDFLAGS)" LDLIBS="$(LDLIBS)" \
			HAL_CFLAGS="$(HAL_CFLAGS)" LIBC_STR_CFLAGS="$(LIBC_STR_CFLAGS)"; \
		cp "$$checkout/$(SDK_ARCHIVE)" "$$tmp/archive-$$n.tar.gz"; \
	done; \
	cmp -s "$$tmp/archive-1.tar.gz" "$$tmp/archive-2.tar.gz"
	@echo "  REPRODUCIBLE OK ($(SDK_NAME).tar.gz)"
