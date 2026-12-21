# Source SDK export, standalone verification, and byte-identical ELF check.

SDK_DIR ?= $(HOME)/.cache/os-sdk

sdk:
	@if [ -z "$(strip $(SDK_DIR))" ]; then \
		printf 'SDK_DIR must not be empty\n' >&2; exit 1; \
	fi
	@rm -rf "$(SDK_DIR)"
	@$(call MKDIR_P,$(SDK_DIR)/kernel)
	@cp -R boards drivers fs lib mk os "$(SDK_DIR)/"
	@cp -R kernel/include kernel/src kernel/arch "$(SDK_DIR)/kernel/"
	@cp kernel/module.mk kernel/Makefile "$(SDK_DIR)/kernel/"
	@cp Makefile "$(SDK_DIR)/Makefile"
	@find "$(SDK_DIR)" \( -name '.git*' -o -name 'build' \) -exec rm -rf {} +
	@{ \
		printf '# Source SDK entrypoint for standalone application builds.\n'; \
		printf 'SDK_ROOT_DIR := $$(patsubst %%/,%%,$$(dir $$(abspath $$(lastword $$(MAKEFILE_LIST)))))\n'; \
		printf 'APP_DIR      ?= $$(CURDIR)\n'; \
		printf 'OUT_DIR      ?= $$(abspath $$(APP_DIR))/build/$$(or $$(TARGET),host)/$$(or $$(TOOLCHAIN),gcc)/$$(or $$(BUILD),debug)\n'; \
		printf '\n'; \
		printf 'SDK_GOALS := $$(if $$(strip $$(MAKECMDGOALS)),$$(MAKECMDGOALS),all)\n'; \
		printf '.PHONY: sdk-standalone-build $$(SDK_GOALS)\n'; \
		printf '$$(SDK_GOALS): sdk-standalone-build ;\n'; \
		printf '\n'; \
		printf 'sdk-standalone-build:\n'; \
		printf '\t@+$$(MAKE) --no-print-directory -C "$$(SDK_ROOT_DIR)" \\\n'; \
		printf '\t\tSDK_MODE=1 APP_DIR="$$(abspath $$(APP_DIR))" OUT_DIR="$$(abspath $$(OUT_DIR))" \\\n'; \
		printf '\t\t$$(if $$(TARGET),TARGET="$$(TARGET)",) \\\n'; \
		printf '\t\t$$(if $$(BUILD),BUILD="$$(BUILD)",) \\\n'; \
		printf '\t\t$$(if $$(TOOLCHAIN),TOOLCHAIN="$$(TOOLCHAIN)",) \\\n'; \
		printf '\t\t$$(MAKECMDGOALS)\n'; \
	} > "$(SDK_DIR)/os-sdk.mk"
	@echo "  SDK $(SDK_DIR)"

check-sdk:
	@+set -eu; \
	tmp=$$(mktemp -d "$${TMPDIR:-/tmp}/os-sdk-check.XXXXXX"); \
	trap 'rm -rf "$$tmp"' EXIT; \
	sdk_tmp="$$tmp/os-sdk"; \
	$(MAKE) --no-print-directory sdk SDK_DIR="$$sdk_tmp"; \
	for forbidden in .git docs web apps build; do \
		test ! -e "$$sdk_tmp/$$forbidden" || { printf 'SDK must exclude %s\n' "$$forbidden" >&2; exit 1; }; \
	done; \
	for extra in $$(ls -A "$$sdk_tmp/kernel"); do \
		case "$$extra" in \
			Makefile|module.mk|arch|include|src) ;; \
			*) printf 'Unexpected entry in SDK kernel/: %s\n' "$$extra" >&2; exit 1 ;; \
		esac; \
	done; \
	test -f "$$sdk_tmp/os-sdk.mk"; \
	for header in kernel/include/kernel/*.h; do \
		[ -f "$$header" ] || continue; \
		cmp -s "$$header" "$$sdk_tmp/$$header" || { printf 'SDK header mismatch: %s\n' "$$header" >&2; exit 1; }; \
	done; \
	for header in os/include/os/*.h os/include/os/*.hpp; do \
		[ -f "$$header" ] || continue; \
		cmp -s "$$header" "$$sdk_tmp/$$header" || { printf 'SDK header mismatch: %s\n' "$$header" >&2; exit 1; }; \
	done; \
	for header in lib/libc/include/*.h lib/posix/include/*.h; do \
		[ -f "$$header" ] || continue; \
		cmp -s "$$header" "$$sdk_tmp/$$header" || { printf 'SDK header mismatch: %s\n' "$$header" >&2; exit 1; }; \
	done; \
	cp -R "$(CURDIR)/tests/sdk-consumer" "$$tmp/consumer"; \
	$(MAKE) --no-print-directory firmware \
		TARGET="$(TARGET)" BUILD="$(BUILD)" TOOLCHAIN="$(TOOLCHAIN)" \
		APP_DIR="$(CURDIR)/tests/sdk-consumer" OUT_DIR="$$tmp/full-build"; \
	$(MAKE) --no-print-directory -C "$$tmp/consumer" \
		SDK_DIR="$$sdk_tmp" OUT_DIR="$$tmp/sdk-build" \
		TARGET="$(TARGET)" BUILD="$(BUILD)" TOOLCHAIN="$(TOOLCHAIN)" all; \
	elf_name="$(notdir $(OUT_BIN))"; \
	test -s "$$tmp/full-build/$$elf_name"; \
	test -s "$$tmp/sdk-build/$$elf_name"; \
	test -n "$$(find "$$sdk_tmp/build/$(TARGET)/$(TOOLCHAIN)/$(BUILD)" -name '*.o' -print -quit)"; \
	cmp "$$tmp/full-build/$$elf_name" "$$tmp/sdk-build/$$elf_name"
	@echo "  SDK VERIFIED (TARGET=$(TARGET) BUILD=$(BUILD) byte-identical ELF)"

check-reproducible:
	@+set -eu; \
	if [ -n "$$(git status --porcelain)" ]; then \
		printf 'check-reproducible requires a clean Git checkout\n' >&2; exit 1; \
	fi; \
	tmp=$$(mktemp -d "$${TMPDIR:-/tmp}/os-repro.XXXXXX"); \
	trap 'rm -rf "$$tmp"' EXIT; \
	commit=$$(git rev-parse HEAD); \
	checkout="$$tmp/checkout"; \
	elf_name="$(notdir $(OUT_BIN))"; \
	for n in 1 2; do \
		rm -rf "$$checkout"; \
		git clone --quiet --no-hardlinks --no-checkout "$(CURDIR)" "$$checkout"; \
		git -C "$$checkout" checkout --quiet --detach "$$commit"; \
		git -C "$$checkout" -c protocol.file.allow=always -c submodule.kernel.url="$(CURDIR)/kernel" submodule update --init -- kernel; \
		$(MAKE) --no-print-directory -C "$$checkout" firmware \
			TARGET="$(TARGET)" BUILD="$(BUILD)" TOOLCHAIN="$(TOOLCHAIN)" ENABLE_LTO="$(ENABLE_LTO)" \
			APP_DIR="$$checkout/tests/sdk-consumer" OUT_DIR="$$tmp/out-$$n"; \
	done; \
	cmp -s "$$tmp/out-1/$$elf_name" "$$tmp/out-2/$$elf_name"
	@echo "  REPRODUCIBLE OK (TARGET=$(TARGET) BUILD=$(BUILD))"
