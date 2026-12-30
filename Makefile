# Wrapper Makefile for yams (Meson/Ninja backend)

.DEFAULT_GOAL := help

CYAN  := $(shell printf "\033[36m")
GREEN := $(shell printf "\033[32m")
RESET := $(shell printf "\033[0m")
BOLD  := $(shell printf "\033[1m")

ARCH         := $(shell uname -m)
OS           := $(shell uname -s)
PREFIX       ?= /usr/local
# Base Flags
COMMON_FLAGS := -O3 -fno-plt

ifeq ($(ARCH), x86_64)
    OPTIM_FLAGS := -march=native -mtune=native
else ifeq ($(ARCH), aarch64)
    OPTIM_FLAGS := -march=native
endif

FULL_CFLAGS := $(COMMON_FLAGS) $(OPTIM_FLAGS)

help: ## Show this help message
	@echo "Usage: make [target]"
	@echo ""
	@echo "Build targets:"
	@grep -E '^[a-zA-Z_-]+:.*?## .*$$' $(MAKEFILE_LIST) | sort | awk 'BEGIN {FS = ":.*?## "}; {printf "  \033[36m%-10s\033[0m %s\n", $$1, $$2}'
	@echo ""
	@echo "Binary sizes (x86_64 Linux):"
	@echo "  make run           ~ 300 kB (debug, dynamically linked, unstripped)"
	@echo "  make release       ~ 1.5 MB (release, statically linked, stripped)"
	@echo "  make release-dynamic ~ 250 kB (release, dynamically linked, stripped)"
	@echo "  make install       ~ 1.5 MB (release, statically linked, installed)"
	@echo "  make install-dynamic ~ 250 kB (release, dynamically linked, installed)"
	@echo ""
	@echo "Static builds require static library versions of all dependencies"
	@echo "(libchafa, ffmpeg, glib, ncursesw, panelw, cmocka)."

setup: ## Initialize meson build directory (Debug mode)
	@meson setup build --buildtype=debugoptimized --optimization=3

build: ## Compile yams using Ninja
	@if [ ! -d "build" ]; then meson setup build; fi
	@ninja -C build

run: build ## Run compiled binary (Debug)
	./build/yams

clean: ## Remove build directory
	@rm -rf build

test: ## Build and run unit tests (via ninja test, cmocka native output)
	@echo "$(CYAN)Configuring debug build with tests...$(RESET)"
	@if [ -d "build" ]; then \
		meson setup build --reconfigure --buildtype=debug -Dlogging=true -Dtests=true; \
	else \
		meson setup build --buildtype=debug -Dlogging=true -Dtests=true; \
	fi
	@ninja -C build
	@echo "$(GREEN)Running unit tests...$(RESET)"
	@ninja -C build test

valgrind: build ## Run valgrind leak check on yams (report saved to valgrind_report.txt)
	@script -qfc "timeout 5 valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes --log-file=valgrind_report.txt ./build/yams" /dev/null 2>/dev/null; \
	 printf "$(GREEN)--- Valgrind Summary ---$(RESET)\n"; \
	 grep -E '(definitely|indirectly|possibly|still reachable|ERROR SUMMARY)' valgrind_report.txt | grep -v 'loss record'

ps: build ## Monitor CPU/MEM for 5 seconds using pseudo-tty sandbox
	@echo "Launching yams in TTY sandbox and monitoring for 5 seconds..."
	@# Use script to provide a TTY, timeout to auto-kill, and & to background it
	@script -qfc "timeout 5 ./build/yams" /dev/null >/dev/null 2>&1 & \
	sleep 0.7; \
	YAMS_PID=$$(pgrep -n -f '^./build/yams$$'); \
	if [ -z "$$YAMS_PID" ]; then \
		YAMS_PID=$$(pgrep -x yams | while read p; do \
			[ "$$(readlink -f /proc/$$p/exe 2>/dev/null)" = "$$(readlink -f ./build/yams)" ] && echo $$p; \
		done | tail -n1); \
	fi; \
	if [ -z "$$YAMS_PID" ]; then echo "Failed to capture PID"; exit 1; fi; \
	printf "$(GREEN)%6s %6s %8s$(RESET)\n" "%CPU" "%MEM" "RSS"; \
	for i in {1..5}; do \
		ps -p $$YAMS_PID -o %cpu,%mem,rss --no-headers 2>/dev/null || break; \
		sleep 1; \
	done; \
	printf "$(GREEN)--- Resource Check Complete ---$(RESET)\n"

release: clean ## Build a stripped static release binary without debug/tests
	@meson setup build \
		--buildtype=release \
		--optimization=3 \
		-Db_lto=true \
		-Dstrip=true \
		-Dtests=false \
		-Dlogging=false \
		-Dc_args="$(FULL_CFLAGS) -static"
	@ninja -C build
	@echo ""
	@echo "\033[32m--- Binary Info ---\033[0m"
	@ls -lh build/yams

release-dynamic: clean ## Build a stripped dynamically-linked release binary
	@meson setup build \
		--buildtype=release \
		--optimization=3 \
		-Db_lto=true \
		-Dstrip=true \
		-Dtests=false \
		-Dlogging=false \
		-Dc_args="$(FULL_CFLAGS)"
	@ninja -C build
	@echo ""
	@echo "\033[32m--- Binary Info ---\033[0m"
	@ls -lh build/yams

install: ## Build static release binary and install to system
	@echo "$(CYAN)Configuring static release build...$(RESET)"
	@if [ -d "build" ] && [ ! -f "build/meson-info/meson-info.json" ]; then \
		echo "Removing stale, non-meson build directory"; \
		rm -rf build; \
	fi
	@if [ -d "build" ]; then \
		meson configure build --buildtype=release \
		--optimization=3 \
		-Db_lto=true \
		-Dstrip=true \
		-Dtests=false \
		-Dlogging=false \
		-Dc_args="$(FULL_CFLAGS) -static"; \
	else \
		meson setup build \
		--buildtype=release \
		--optimization=3 \
		-Db_lto=true \
		-Dstrip=true \
		-Dtests=false \
		-Dlogging=false \
		-Dc_args="$(FULL_CFLAGS) -static"; \
	fi
	@ninja -C build
	@echo "$(GREEN)Installing to system...$(RESET)"
	@sudo ninja -C build install
install-dynamic: ## Build dynamically-linked release binary and install to system
	@echo "$(CYAN)Configuring dynamic release build...$(RESET)"
	@if [ -d "build" ] && [ ! -f "build/meson-info/meson-info.json" ]; then \
		echo "Removing stale, non-meson build directory"; \
		rm -rf build; \
	fi
	@if [ -d "build" ]; then \
		meson configure build --buildtype=release \
		--optimization=3 \
		-Db_lto=true \
		-Dstrip=true \
		-Dtests=false \
		-Dlogging=false \
		-Dc_args="$(FULL_CFLAGS)"; \
	else \
		meson setup build \
		--buildtype=release \
		--optimization=3 \
		-Db_lto=true \
		-Dstrip=true \
		-Dtests=false \
		-Dlogging=false \
		-Dc_args="$(FULL_CFLAGS)"; \
	fi
	@ninja -C build
	@echo "$(GREEN)Installing to system...$(RESET)"
	@sudo ninja -C build install
	@if [ -d "$(DESTDIR)$(PREFIX)/share/man/man1" ] || install -d "$(DESTDIR)$(PREFIX)/share/man/man1"; then \
		install -m 644 docs/yams.1 "$(DESTDIR)$(PREFIX)/share/man/man1/yams.1"; \
	fi
uninstall: ## Remove yams from the system (via meson/ninja manifest)
	@if [ -d "build" ]; then \
		sudo ninja -C build uninstall; \
	else \
		sudo rm -f /usr/local/bin/yams; \
		echo "Warning: no build directory found; removed binary only."; \
	fi
	@sudo rm -f "$(DESTDIR)$(PREFIX)/share/man/man1/yams.1"
