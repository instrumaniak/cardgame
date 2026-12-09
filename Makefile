CXX       := g++
CXXFLAGS  := -std=c++17 -Wall -Wextra -O2 -I vendor/raylib -I src
LDFLAGS   := -L vendor/raylib -lraylib -lm -lpthread -ldl -lrt -lX11
SRC       := src/main.cpp \
            src/core/resource.cpp \
            src/core/layout.cpp \
            src/core/screen.cpp \
            src/core/typography.cpp \
            src/core/components.cpp \
            src/input/input.cpp \
            src/render/card_draw.cpp \
            src/render/board_draw.cpp \
            src/render/hero_panel.cpp \
            src/render/hero_draw.cpp \
            src/render/hud_draw.cpp \
            src/render/map_draw.cpp \
            src/render/menu_draw.cpp \
            src/render/overlay.cpp \
            src/screens/home_screen.cpp \
            src/screens/game_screen.cpp \
            src/screens/win_screen.cpp \
            src/screens/lose_screen.cpp \
            src/logic/items.cpp \
            src/logic/account.cpp \
            src/logic/level_config.cpp \
            src/logic/board_gen.cpp \
            src/logic/turn_flow.cpp \
            src/logic/combat.cpp \
            src/logic/card_effects.cpp \
            src/data/game_data.cpp \
            src/anim/anim.cpp \
            src/core/sfx.cpp
OBJ       := $(patsubst src/%.cpp,build/%.o,$(SRC))
TARGET    := build/cardgame

# Test configuration
TEST_CXXFLAGS := -std=c++17 -Wall -Wextra -g -O0 -I vendor/raylib -I src
TEST_SRC      := src/test_main.cpp
TEST_LOGIC_SRC := $(wildcard src/logic/*.cpp)
TEST_DATA_SRC := $(wildcard src/data/*.cpp)
TEST_ANIM_SRC := $(wildcard src/anim/*.cpp)
TEST_TARGET   := build/run_tests

all: $(TARGET)

build:
	mkdir -p build

$(TARGET): $(OBJ) | build
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

build/%.o: src/%.cpp | build
	mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

run: $(TARGET)
	./$(TARGET)

debug: CXXFLAGS += -g -O0 -DDEBUG
debug: $(TARGET)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

$(TEST_TARGET): $(TEST_SRC) $(TEST_LOGIC_SRC) $(TEST_DATA_SRC) $(TEST_ANIM_SRC) | build
	$(CXX) $(TEST_CXXFLAGS) -o $@ $^ -lm

clean:
	rm -rf build

format:
	clang-format -i src/**/*.cpp src/**/*.h

format-check:
	clang-format --dry-run --Werror src/**/*.cpp src/**/*.h

.PHONY: all run debug test clean format format-check
