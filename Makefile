# Build the game: `make` (only changed files are recompiled), `make clean`.
# The web version: `make web` (see below). Development tools and design
# previews live in dev/ (see further down).
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
SRC      := $(wildcard src/*.cpp)
OBJ      := $(SRC:src/%.cpp=build/%.o)

game: $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

build/%.o: src/%.cpp | build
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

build:
	mkdir -p build

# ---- Web build (web/) ----
# For the website: the same game without EXIT and quit keys (WEB_BUILD in
# src/config.h), built separately in build/web, the program in web/game.
#   make web                        scores file: scores.txt in the folder it runs in
#   make web SCORES=path/to/file    another scores file (relative: to that folder)
# For now WEB_CXX is the normal compiler (to try the web build in a
# terminal); for WebAssembly it becomes Emscripten: make web WEB_CXX=em++
# (see README.md). After changing SCORES or WEB_CXX: make clean-web first.
WEB_CXX ?= $(CXX)
SCORES  ?= scores.txt
WEB_OBJ := $(SRC:src/%.cpp=build/web/%.o)

web: web/game
web/game: $(WEB_OBJ)
	mkdir -p web
	$(WEB_CXX) $(CXXFLAGS) -o $@ $^

build/web/%.o: src/%.cpp
	mkdir -p build/web
	$(WEB_CXX) $(CXXFLAGS) -DWEB_BUILD '-DSCORES_FILE="$(SCORES)"' -MMD -MP -c $< -o $@

clean-web:
	rm -rf build/web web/game

# ---- Development (dev/) ----

# Tools: the game without its main(), plus their own (dev/tools/<name>.cpp).
#   make bosstest   pick a boss and fight it           ./dev/bosstest
#   make skyshow    the game plays itself, stage 1-12  ./dev/skyshow
#   make tools      both
TOOLS := bosstest skyshow
TOOL_BINS := $(TOOLS:%=dev/%)
tools: $(TOOL_BINS)
$(TOOLS): %: dev/%
dev/%: $(filter-out build/main.o,$(OBJ)) build/dev/%.o
	$(CXX) $(CXXFLAGS) -o $@ $^

build/dev/%.o: dev/tools/%.cpp | build
	mkdir -p build/dev
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

# Design previews (not part of the game): `make previews`.
# Every dev/previews/<group>/<name>.cpp becomes the program
# dev/previews/<group>/<name>.
PREVIEWS := $(patsubst %.cpp,%,$(wildcard dev/previews/*/*.cpp))
previews: $(PREVIEWS)

dev/previews/%: dev/previews/%.cpp dev/previews/preview_common.h dev/previews/designs.h dev/previews/anim.h src/designs.h
	$(CXX) $(CXXFLAGS) -o $@ $<

# Everything: the game, the web build, the tools and the previews.
all: game web tools previews

clean:
	rm -rf build game web/game $(TOOL_BINS) $(PREVIEWS)

.PHONY: all clean clean-web web previews tools $(TOOLS)
.SECONDARY: $(TOOLS:%=build/dev/%.o)
-include $(OBJ:.o=.d) $(WEB_OBJ:.o=.d) $(TOOLS:%=build/dev/%.d)
