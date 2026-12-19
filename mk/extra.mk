# Discovery, documentation, web, and clean targets.

components-list:
	@printf 'TARGET:         %s (valid: %s)\n' '$(TARGET)' '$(VALID_TARGETS)'
	@printf 'BUILD:          %s (valid: %s)\n' '$(BUILD)' '$(VALID_BUILDS)'
	@printf 'KERNEL_MODULES: %s (valid: %s)\n' '$(if $(strip $(KERNEL_MODULES)),$(KERNEL_MODULES),(none))' '$(VALID_KMODS)'
	@printf 'OS_SERVICES:    %s (valid: %s)\n' '$(if $(strip $(OS_SERVICES)),$(OS_SERVICES),(none))' '$(VALID_OS_SERVICES)'
	@printf 'DRIVERS:        %s (valid: %s)\n' '$(if $(strip $(DRIVERS)),$(DRIVERS),(none))' '$(VALID_DRIVERS)'
	@printf 'FILESYSTEMS:    %s (valid: %s)\n' '$(if $(strip $(FILESYSTEMS)),$(FILESYSTEMS),(none))' '$(VALID_FILESYSTEMS)'
	@printf 'LIBS:           %s (valid: %s)\n' '$(if $(strip $(LIBS)),$(LIBS),(none))' '$(VALID_LIBS)'

apps-list:
	@{ \
		for d in apps/*/; do [ -d "$$d" ] || continue; n=$${d#apps/}; echo "$${n%/}"; done; \
		git config --file .gitmodules --get-regexp '^submodule\..*\.path$$' 2>/dev/null | awk '{print $$2}' | sed -n 's#^apps/##p'; \
	} | sort -u | while IFS= read -r name; do \
		[ -n "$$name" ] || continue; \
		sel=no; for s in $(APPS); do [ "$$s" = "$$name" ] && sel=yes; done; \
		state=unfetched; [ -f "apps/$$name/Makefile" ] && state=ready; \
		printf '%-16s state=%-10s selected=%s\n' "$$name" "$$state" "$$sel"; \
	done

apps-fetch:
	@if [ -z "$(strip $(APPS))" ]; then \
		printf 'No APPS selected; specify APPS="<name ...>" to fetch submodule apps.\n'; \
	else \
		paths=""; \
		for a in $(APPS); do \
			if grep -q "path = apps/$$a" .gitmodules 2>/dev/null; then \
				if [ -f "apps/$$a/Makefile" ] && { [ -f "apps/$$a/.git" ] || [ -d "apps/$$a/.git" ]; }; then \
					printf 'App apps/%s is already initialized locally.\n' "$$a"; \
				else \
					paths="$$paths apps/$$a"; \
				fi; \
			elif [ -f "apps/$$a/Makefile" ]; then \
				printf 'App apps/%s is already present locally.\n' "$$a"; \
			else \
				printf "Error: app 'apps/%s' is not declared in .gitmodules\n" "$$a" >&2; \
				exit 1; \
			fi; \
		done; \
		if [ -n "$$paths" ]; then \
			git submodule update --init -- $$paths; \
		fi; \
	fi

BENCH_REPORT ?= build/rtos-benchmark/report.md

bench-readme:
	@if [ "$(origin BENCH_REPORT)" != "command line" ] && [ "$(origin BENCH_REPORT)" != "environment" ] || [ ! -f "$(BENCH_REPORT)" ]; then \
		python3 tools/example_benchmark.py --report "$(BENCH_REPORT)"; \
	fi
	python3 tools/example_benchmark.py --update-readme-from "$(BENCH_REPORT)"

docs:
	@$(call MKDIR_P,build/docs)
	@command -v doxygen >/dev/null || { echo "doxygen is required for 'make docs'" >&2; exit 1; }
	@command -v dot >/dev/null || { echo "Graphviz dot is required for 'make docs'" >&2; exit 1; }
	doxygen docs/Doxyfile
	@test -s build/docs/html/index.html

check-docs:
	python3 tools/check_docs.py

web:
	python3 web/build.py --repo-root . --out web/dist

clean:
	@$(call RM_RF,build compile_commands.json)
	@$(MAKE) --no-print-directory -C kernel clean

rebuild:
	@$(MAKE) --no-print-directory TARGET=$(TARGET) BUILD=$(BUILD) clean
	@$(MAKE) --no-print-directory TARGET=$(TARGET) BUILD=$(BUILD) TOOLCHAIN=$(TOOLCHAIN) ENABLE_LTO=$(ENABLE_LTO) \
		APPS="$(APPS)" KERNEL_MODULES="$(KERNEL_MODULES)" OS_SERVICES="$(OS_SERVICES)" \
		DRIVERS="$(DRIVERS)" FILESYSTEMS="$(FILESYSTEMS)" LIBS="$(LIBS)" firmware
