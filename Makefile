# Graphicx - draw pictures, animations and video in a text terminal.
#
#   make            library (build/libgraphicx.a) + tools + examples
#   make lib        only the library
#   make test       build and run the unit tests
#   make screenshots  every example's screen as docs/img/examples/<name>.png (gfx-snap)
#   make clean
#   UPDATE=0        do not sync / update the git submodules first (every make
#                   does by default, recursively, in a git checkout)
#
# Outputs: build/libgraphicx.a, bin/gfx-convert, bin/gfx-play, bin/example-*
# To use the library elsewhere: add -I<graphicx>/include and link
# build/libgraphicx.a (or compile the files in src/ into your project).

# Submodules: every `make` syncs and updates them (recursively) first, as
# `git submodule sync --recursive` and `git submodule update --init --recursive`;
# `make UPDATE=0` leaves them alone.  Only in a git checkout (.git, a directory
# or, inside another project, a file); offline it warns and builds as it is.
UPDATE ?= 1
ifeq ($(UPDATE),1)
ifneq ($(wildcard .git),)
$(info submodules: git submodule sync / update --init --recursive (make UPDATE=0 skips))
SUBMODULES_UPDATED := $(shell git submodule sync --recursive >/dev/null 2>&1; git submodule update --init --recursive >/dev/null 2>&1 || echo "warning: git submodule update failed (offline?); building with the submodules as they are; UPDATE=0 skips this" >&2)
endif
endif

CXX      ?= c++
CXXFLAGS ?= -O2
CXXFLAGS += -std=c++11 -Wall -Wextra -Wpedantic -MMD -MP -Iinclude -isystem third_party

LIB      := build/libgraphicx.a
LIB_SRCS := src/graphicx.cpp src/image_io.cpp src/terminal.cpp src/color.cpp src/canvas.cpp src/ui.cpp src/widgets.cpp src/png.cpp \
            src/layout.cpp src/actions.cpp src/dialogs.cpp src/testing.cpp \
            src/views.cpp src/richtext.cpp src/controls.cpp src/form.cpp src/charts.cpp src/maps.cpp src/export.cpp
LIB_OBJS := $(LIB_SRCS:src/%.cpp=build/%.o)

TOOLS    := bin/gfx-convert bin/gfx-play bin/gfx-snap
EXAMPLES := $(patsubst examples/%.cpp,bin/example-%,$(wildcard examples/*.cpp))
TESTS    := bin/test-graphicx bin/test-ui bin/test-core bin/test-views bin/test-controls bin/test-export bin/test-security bin/test-maps

.PHONY: all lib tools examples test screenshots clean

all: lib tools examples

lib: $(LIB)

tools: $(TOOLS)

examples: $(EXAMPLES)

$(LIB): $(LIB_OBJS)
	@mkdir -p $(dir $@)
	ar rcs $@ $^

build/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

bin/gfx-%: tools/gfx-%.cpp $(LIB)
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $< $(LIB) -o $@

bin/example-%: examples/%.cpp $(LIB)
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $< $(LIB) -o $@

bin/test-graphicx: tests/test_graphicx.cpp $(LIB)
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $< $(LIB) -o $@

bin/test-ui: tests/test_ui.cpp $(LIB)
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $< $(LIB) -o $@

bin/test-core: tests/test_core.cpp $(LIB)
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $< $(LIB) -o $@

bin/test-%: tests/test_%.cpp $(LIB)
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $< $(LIB) -o $@

test: $(TESTS)
	./bin/test-graphicx
	./bin/test-ui
	./bin/test-core
	./bin/test-views
	./bin/test-controls
	./bin/test-export
	./bin/test-security
	./bin/test-maps

screenshots: tools examples
	sh tools/screenshots.sh

clean:
	rm -rf build bin

-include $(LIB_OBJS:.o=.d)
