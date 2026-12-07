# Build the game: `make` (only changed files are recompiled), `make clean`.
# The web versions: `make web` and `make wasm` (see below). Development
# tools and design previews live in dev/ (see further down).
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
SRC      := $(wildcard src/*.cpp)
OBJ      := $(SRC:src/%.cpp=build/%.o)

# The version every build carries (src/version.cpp; shown in the main menu,
# web/version.txt for the website): the git tag, like v1.1.0 (with
# -N-g<commit> after it past the tag, -dirty with uncommitted changes).
# GitHub Actions passes the tag name: make wasm VERSION=v1.1.0
VERSION ?= $(shell git describe --tags --always --dirty 2>/dev/null || echo dev)
VERSION := $(VERSION)
VERSION_FLAG := '-DGAME_VERSION="$(VERSION)"'

game: $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

build/%.o: src/%.cpp | build
	$(CXX) $(CXXFLAGS) $(VERSION_FLAG) -MMD -MP -c $< -o $@

build:
	mkdir -p build

# Rewritten only when VERSION changes, so only then is version.cpp rebuilt.
build/version.stamp: FORCE | build
	@echo '$(VERSION)' | cmp -s - $@ || echo '$(VERSION)' > $@
build/version.o build/web/version.o build/wasm/version.o: build/version.stamp
FORCE:

# ---- Web build (web/) ----
# For the website: the same game without EXIT and quit keys (WEB_BUILD in
# src/config.h), built separately in build/web, the program in web/game.
#   make web                        scores file: scores.txt in the folder it runs in
#   make web SCORES=path/to/file    another scores file (relative: to that folder)
# It's built with the normal compiler, to try the web build in a terminal;
# the one for the browser is `make wasm` (next section). After changing
# SCORES or WEB_CXX: make clean-web first.
WEB_CXX ?= $(CXX)
SCORES  ?= scores.txt
WEB_OBJ := $(SRC:src/%.cpp=build/web/%.o)

web: web/game
web/game: $(WEB_OBJ)
	mkdir -p web
	$(WEB_CXX) $(CXXFLAGS) -o $@ $^

build/web/%.o: src/%.cpp
	mkdir -p build/web
	$(WEB_CXX) $(CXXFLAGS) $(VERSION_FLAG) -DWEB_BUILD '-DSCORES_FILE="$(SCORES)"' -MMD -MP -c $< -o $@

clean-web:
	rm -rf build/web web/game

# ---- WebAssembly build (web/sternensturm.*) ----
# The game for the browser, compiled with Emscripten: the same sources as
# `make web`, except src/terminal.cpp, replaced by src/web/terminal.cpp (the
# page provides output, input and waiting; see README.md). Objects in
# build/wasm. Makes the three files each release carries:
#   web/sternensturm.js     the ES module loader (default export createModule)
#   web/sternensturm.wasm   the game
#   web/version.txt         its version
# High scores: /sternensturm/scores.txt, kept in the browser's IndexedDB
# (src/web/scores.pre.js). -sDYNAMIC_EXECUTION=0: no eval / new Function in
# the loader, so the page's CSP only needs 'wasm-unsafe-eval'.
#   make wasm          with em++ installed (Emscripten)
#   make wasm-docker   without: in the emscripten/emsdk Docker image
EMCXX      ?= em++
EMSDK_IMAGE := emscripten/emsdk:7.0.1
WASM_SRC   := $(filter-out src/terminal.cpp,$(SRC)) src/web/terminal.cpp
WASM_OBJ   := $(WASM_SRC:src/%.cpp=build/wasm/%.o)
WASM_FLAGS := -DWEB_BUILD '-DSCORES_FILE="/sternensturm/scores.txt"'
WASM_LINK  := --pre-js src/web/scores.pre.js -lidbfs.js \
              -sASYNCIFY -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web \
              -sALLOW_MEMORY_GROWTH=1 -sDYNAMIC_EXECUTION=0

wasm: web/sternensturm.js web/version.txt

web/sternensturm.js: $(WASM_OBJ) src/web/scores.pre.js
	mkdir -p web
	$(EMCXX) $(CXXFLAGS) $(WASM_OBJ) $(WASM_LINK) -o $@

web/version.txt: build/version.stamp
	mkdir -p web
	cp $< $@

build/wasm/%.o: src/%.cpp
	mkdir -p $(dir $@)
	$(EMCXX) $(CXXFLAGS) -Isrc $(VERSION_FLAG) $(WASM_FLAGS) -MMD -MP -c $< -o $@

# The image has no make: install it, build as root, then give the files
# back to you. The version comes from here (git in the container may refuse
# the mounted folder).
wasm-docker:
	docker run --rm -v "$(CURDIR)":/src -w /src $(EMSDK_IMAGE) sh -c \
	  'apt-get update -qq && apt-get install -y -qq make >/dev/null && \
	   make wasm VERSION=$(VERSION); status=$$?; \
	   chown -R $(shell id -u):$(shell id -g) build web; exit $$status'

clean-wasm:
	rm -rf build/wasm web/sternensturm.js web/sternensturm.wasm web/version.txt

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

dev/previews/%: dev/previews/%.cpp dev/previews/preview_common.h dev/previews/designs.h dev/previews/anim.h src/designs.h \
                     src/colors.h src/tick.h
	$(CXX) $(CXXFLAGS) -o $@ $<

# Everything: the game, the web build, the tools and the previews.
all: game web tools previews

clean:
	rm -rf build game web/game web/sternensturm.js web/sternensturm.wasm web/version.txt \
	       $(TOOL_BINS) $(PREVIEWS)

.PHONY: all clean clean-web clean-wasm web wasm wasm-docker previews tools $(TOOLS) FORCE
.SECONDARY: $(TOOLS:%=build/dev/%.o)
-include $(OBJ:.o=.d) $(WEB_OBJ:.o=.d) $(WASM_OBJ:.o=.d) $(TOOLS:%=build/dev/%.d)
