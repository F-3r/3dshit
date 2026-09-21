SHELL := /bin/sh

APP := 3dshit
BUILD_DIR := build
RAYLIB_DIR := vendor/raylib
RAYLIB_SRC := $(RAYLIB_DIR)/src
APP_SOURCES := $(wildcard src/*.cpp)
CORE_TEST_SOURCES := $(wildcard tests/*.cpp) $(wildcard tests/core/*.cpp)
CORE_LIBRARY_SOURCES := $(filter-out src/main.cpp src/live_app.cpp,$(APP_SOURCES))
RAYLIB_SOURCES := rcore.c rshapes.c rtextures.c rtext.c rmodels.c raudio.c rglfw.c

CPPFLAGS := -Iinclude -I$(RAYLIB_SRC)
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -pthread -MMD -MP
RAYLIB_CPPFLAGS := -I$(RAYLIB_SRC) -I$(RAYLIB_SRC)/external/glfw/include \
	-DPLATFORM_DESKTOP_GLFW -DGRAPHICS_API_OPENGL_33 -D_GNU_SOURCE

MAC_BUILD := $(BUILD_DIR)/mac
MAC_APP_OBJECTS := $(patsubst src/%.cpp,$(MAC_BUILD)/app/%.o,$(APP_SOURCES))
MAC_RAYLIB_OBJECTS := $(patsubst %.c,$(MAC_BUILD)/raylib/%.o,$(RAYLIB_SOURCES))
MAC_BINARY := $(MAC_BUILD)/$(APP)
MAC_CC := xcrun clang
MAC_CXX := xcrun clang++
MAC_FRAMEWORKS := -framework CoreVideo -framework IOKit -framework Cocoa \
	-framework GLUT -framework OpenGL

LINUX_BUILD := $(BUILD_DIR)/linux
LINUX_APP_OBJECTS := $(patsubst src/%.cpp,$(LINUX_BUILD)/app/%.o,$(APP_SOURCES))
LINUX_RAYLIB_OBJECTS := $(patsubst %.c,$(LINUX_BUILD)/raylib/%.o,$(RAYLIB_SOURCES))
LINUX_BINARY := $(LINUX_BUILD)/$(APP)
LINUX_CC ?= clang
LINUX_CXX ?= clang++
LINUX_RAYLIB_CPPFLAGS := $(RAYLIB_CPPFLAGS) -D_GLFW_X11
LINUX_LIBS := -lGL -lm -lpthread -ldl -lrt -lX11

PACKAGE_DIR ?= dist
MAC_PACKAGE := $(PACKAGE_DIR)/3dshit-mac.tar.gz
LINUX_PACKAGE := $(PACKAGE_DIR)/3dshit-linux.tar.gz

CORE_BUILD := $(BUILD_DIR)/core
CORE_TEST_SOURCES := $(filter-out tests/adversarial_scripts_test.cpp tests/bounded_fuzz_test.cpp,$(CORE_TEST_SOURCES))
CORE_TEST_OBJECTS := $(patsubst tests/%.cpp,$(CORE_BUILD)/tests/%.o,$(CORE_TEST_SOURCES))
CORE_LIBRARY_OBJECTS := $(patsubst src/%.cpp,$(CORE_BUILD)/src/%.o,$(CORE_LIBRARY_SOURCES))
CORE_TEST_BINARY := $(CORE_BUILD)/core-tests
ADVERSARIAL_TEST_OBJECT := $(CORE_BUILD)/tests/adversarial_scripts_test.o
ADVERSARIAL_TEST_BINARY := $(CORE_BUILD)/adversarial-tests
FUZZ_TEST_OBJECT := $(CORE_BUILD)/tests/bounded_fuzz_test.o
FUZZ_TEST_BINARY := $(CORE_BUILD)/bounded-fuzz-tests
ifeq ($(shell uname -s),Darwin)
CORE_CXX := xcrun clang++
else
CORE_CXX ?= clang++
endif

.PHONY: mac linux package-mac package-linux test-core test-adversarial test-fuzz test-cli test-headless test-deterministic-capture clean check-source check-raylib check-macos check-linux check-core-toolchain

mac: check-macos check-source check-raylib $(MAC_BINARY)

linux: check-linux check-source check-raylib $(LINUX_BINARY)

package-mac: mac
	@scripts/package-release.sh mac $(MAC_PACKAGE)

package-linux: linux
	@scripts/package-release.sh linux $(LINUX_PACKAGE)

test-core: check-core-toolchain
	@test -n "$(CORE_TEST_SOURCES)" || { echo "error: no core tests found under tests/" >&2; exit 1; }
	@$(MAKE) --no-print-directory $(CORE_TEST_BINARY)
	@$(CORE_TEST_BINARY)

test-adversarial: check-core-toolchain
	@$(MAKE) --no-print-directory $(ADVERSARIAL_TEST_BINARY)
	@scripts/run-with-timeout.sh 5 $(ADVERSARIAL_TEST_BINARY)

test-fuzz: check-core-toolchain
	@$(MAKE) --no-print-directory $(FUZZ_TEST_BINARY)
	@scripts/run-with-timeout.sh 5 $(FUZZ_TEST_BINARY)

test-cli: linux
	@sh tests/inspect_json_test.sh $(LINUX_BINARY)
	@sh tests/render_options_test.sh $(LINUX_BINARY)

test-headless: linux
	@command -v xvfb-run >/dev/null 2>&1 || { echo "error: xvfb-run is required; use the container workflow" >&2; exit 1; }
	@mkdir -p test-results
	@rm -f test-results/hello.png
	@xvfb-run -a -s "-screen 0 1440x1000x24" \
		$(LINUX_BINARY) render docs/examples/basics/hello.3dshit --output test-results/hello.png
	@test -s test-results/hello.png || { echo "error: headless render did not create test-results/hello.png" >&2; exit 1; }

test-deterministic-capture: linux
	@command -v xvfb-run >/dev/null 2>&1 || { echo "error: xvfb-run is required; use the container workflow" >&2; exit 1; }
	@sh scripts/verify-deterministic-capture.sh $(LINUX_BINARY) test-results

check-source:
	@test -n "$(APP_SOURCES)" || { echo "error: no C++ sources found under src/*.cpp" >&2; exit 1; }

check-raylib:
	@test -f $(RAYLIB_SRC)/raylib.h || { echo "error: vendored raylib is missing; expected $(RAYLIB_SRC)/raylib.h" >&2; exit 1; }
	@for source in $(RAYLIB_SOURCES); do \
		test -f "$(RAYLIB_SRC)/$$source" || { echo "error: vendored raylib source missing: $(RAYLIB_SRC)/$$source" >&2; exit 1; }; \
	done

check-macos:
	@test "$$(uname -s)" = Darwin || { echo "error: make mac requires macOS" >&2; exit 1; }
	@xcrun --find clang >/dev/null
	@xcrun --find clang++ >/dev/null

check-linux:
	@test "$$(uname -s)" = Linux || { echo "error: this target requires Linux (use make mac on macOS)" >&2; exit 1; }
	@command -v $(LINUX_CC) >/dev/null
	@command -v $(LINUX_CXX) >/dev/null

check-core-toolchain:
	@command -v $(word 1,$(CORE_CXX)) >/dev/null || { echo "error: $(word 1,$(CORE_CXX)) is required for core tests" >&2; exit 1; }

$(MAC_BINARY): $(MAC_APP_OBJECTS) $(MAC_RAYLIB_OBJECTS)
	@mkdir -p $(@D)
	$(MAC_CXX) $(CXXFLAGS) $^ $(MAC_FRAMEWORKS) -o $@

$(MAC_BUILD)/app/%.o: src/%.cpp
	@mkdir -p $(@D)
	$(MAC_CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(MAC_BUILD)/raylib/%.o: $(RAYLIB_SRC)/%.c
	@mkdir -p $(@D)
	$(MAC_CC) $(RAYLIB_CPPFLAGS) -O2 -MMD -MP -c $< -o $@

$(MAC_BUILD)/raylib/rglfw.o: $(RAYLIB_SRC)/rglfw.c
	@mkdir -p $(@D)
	$(MAC_CC) -x objective-c $(RAYLIB_CPPFLAGS) -U_GNU_SOURCE -O2 -MMD -MP -c $< -o $@

$(LINUX_BINARY): $(LINUX_APP_OBJECTS) $(LINUX_RAYLIB_OBJECTS)
	@mkdir -p $(@D)
	$(LINUX_CXX) $(CXXFLAGS) $^ $(LINUX_LIBS) -o $@

$(LINUX_BUILD)/app/%.o: src/%.cpp
	@mkdir -p $(@D)
	$(LINUX_CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(CORE_BUILD)/src/%.o: src/%.cpp
	@mkdir -p $(@D)
	$(CORE_CXX) -Iinclude $(CXXFLAGS) -c $< -o $@

$(CORE_BUILD)/tests/%.o: tests/%.cpp
	@mkdir -p $(@D)
	$(CORE_CXX) -Iinclude $(CXXFLAGS) -c $< -o $@

$(LINUX_BUILD)/raylib/%.o: $(RAYLIB_SRC)/%.c
	@mkdir -p $(@D)
	$(LINUX_CC) $(LINUX_RAYLIB_CPPFLAGS) -O2 -MMD -MP -c $< -o $@

$(CORE_TEST_BINARY): $(CORE_TEST_OBJECTS) $(CORE_LIBRARY_OBJECTS)
	@mkdir -p $(@D)
	$(CORE_CXX) $(CXXFLAGS) $^ -o $@

$(ADVERSARIAL_TEST_BINARY): $(ADVERSARIAL_TEST_OBJECT) $(CORE_LIBRARY_OBJECTS)
	@mkdir -p $(@D)
	$(CORE_CXX) $(CXXFLAGS) $^ -o $@

$(FUZZ_TEST_BINARY): $(FUZZ_TEST_OBJECT) $(CORE_LIBRARY_OBJECTS)
	@mkdir -p $(@D)
	$(CORE_CXX) $(CXXFLAGS) $^ -o $@

clean:
	rm -rf $(BUILD_DIR) dist test-results

-include $(MAC_APP_OBJECTS:.o=.d) $(MAC_RAYLIB_OBJECTS:.o=.d)
-include $(LINUX_APP_OBJECTS:.o=.d) $(LINUX_RAYLIB_OBJECTS:.o=.d)
-include $(CORE_LIBRARY_OBJECTS:.o=.d) $(CORE_TEST_OBJECTS:.o=.d) \
	$(ADVERSARIAL_TEST_OBJECT:.o=.d) $(FUZZ_TEST_OBJECT:.o=.d)
