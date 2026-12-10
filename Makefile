# Compatibility wrapper (T036 full CMake migration).
# The real build lives in CMakeLists.txt; these targets preserve the
# historical `make`, `make test`, `make run`, ... commands used by
# AGENTS.md, README.md and tools/compare (which expects build/cardgame).
#
# Override with:  make CMAKE=/path/to/cmake NINJA=/path/to/ninja test
# (command-line make variables, as documented; environment variables also work)

ifdef CMAKE
CMAKE_BIN := $(CMAKE)
else ifdef CMAKE_BIN
# caller-provided CMAKE_BIN wins as-is
else
CMAKE_BIN := $(shell if command -v cmake >/dev/null 2>&1; then command -v cmake; elif [ -x "$$HOME/.local/bin/cmake" ]; then echo "$$HOME/.local/bin/cmake"; else ls $(HOME)/Android/Sdk/cmake/*/bin/cmake 2>/dev/null | sort -V | tail -n 1; fi)
endif

ifdef NINJA
NINJA_BIN := $(NINJA)
else ifdef NINJA_BIN
# caller-provided NINJA_BIN wins as-is
else
NINJA_BIN := $(shell if command -v ninja >/dev/null 2>&1; then command -v ninja; elif [ -x "$$HOME/.local/bin/ninja" ]; then echo "$$HOME/.local/bin/ninja"; else ls $(HOME)/Android/Sdk/cmake/*/bin/ninja 2>/dev/null | sort -V | tail -n 1; fi)
endif

ifeq ($(strip $(CMAKE_BIN)),)
$(error cmake not found; install CMake >= 3.25 or set CMAKE=/path/to/cmake)
endif

GENERATOR_ARGS := -G Ninja
ifneq ($(strip $(NINJA_BIN)),)
GENERATOR_ARGS += -DCMAKE_MAKE_PROGRAM=$(NINJA_BIN)
endif

BUILD_DIR ?= build

.PHONY: all run debug release test clean format format-check profile sanitize check-data check-assets check-shipping sim

all:
	$(CMAKE_BIN) -S . -B $(BUILD_DIR) $(GENERATOR_ARGS) -DCMAKE_BUILD_TYPE=Release
	$(CMAKE_BIN) --build $(BUILD_DIR) --target cardgame

run: all
	./$(BUILD_DIR)/cardgame

debug:
	$(CMAKE_BIN) -S . -B build-debug $(GENERATOR_ARGS) -DCMAKE_BUILD_TYPE=Debug
	$(CMAKE_BIN) --build build-debug --target cardgame

release:
	$(CMAKE_BIN) -S . -B build-release $(GENERATOR_ARGS) -DCMAKE_BUILD_TYPE=Release
	$(CMAKE_BIN) --build build-release --target cardgame

test:
	$(CMAKE_BIN) -S . -B build-test $(GENERATOR_ARGS) -DCMAKE_BUILD_TYPE=Release -DCARDGAME_BUILD_TESTS=ON
	$(CMAKE_BIN) --build build-test --target run_tests
	./build-test/run_tests

clean:
	rm -rf build*/ dist

format:
	$(CMAKE_BIN) -S . -B $(BUILD_DIR) $(GENERATOR_ARGS) -DCMAKE_BUILD_TYPE=Release
	$(CMAKE_BIN) --build $(BUILD_DIR) --target format

format-check:
	$(CMAKE_BIN) -S . -B $(BUILD_DIR) $(GENERATOR_ARGS) -DCMAKE_BUILD_TYPE=Release
	$(CMAKE_BIN) --build $(BUILD_DIR) --target format-check

# Cardgame Lab (T039): development-only tools, desktop only. Shipping
# builds (`make`, `make debug`) never enable CARDGAME_DEBUG_TOOLS.
profile:
	$(CMAKE_BIN) --preset profile
	$(CMAKE_BIN) --build build-profile --target cardgame

sanitize:
	$(CMAKE_BIN) --preset sanitize
	$(CMAKE_BIN) --build build-sanitize --target run_tests
	./build-sanitize/run_tests

check-data:
	$(CMAKE_BIN) -S . -B $(BUILD_DIR) $(GENERATOR_ARGS) -DCMAKE_BUILD_TYPE=Release
	$(CMAKE_BIN) --build $(BUILD_DIR) --target check-data

check-assets:
	$(CMAKE_BIN) -S . -B $(BUILD_DIR) $(GENERATOR_ARGS) -DCMAKE_BUILD_TYPE=Release
	$(CMAKE_BIN) --build $(BUILD_DIR) --target check-assets

# T039 shipping-leak gate: default builds must contain no lab surface.
check-shipping: all
	python3 tools/lab/check_shipping.py $(BUILD_DIR)/cardgame $(wildcard build-android-arm64-v8a/lib/arm64-v8a/libmain.so) $(wildcard build-android-armeabi-v7a/lib/armeabi-v7a/libmain.so)

sim:
	$(CMAKE_BIN) --preset debug-tools
	$(CMAKE_BIN) --build build-debug-tools --target balance_sim
	./build-debug-tools/balance_sim --runs 500 --out build/debug/sim-greedy.jsonl
	./build-debug-tools/balance_sim --bot random --runs 500 --out build/debug/sim-random.jsonl
	python3 tools/lab/report_sim.py build/debug/sim-greedy.jsonl --compare build/debug/sim-random.jsonl
