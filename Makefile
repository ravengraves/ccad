# ccad Makefile - Self-contained CAD library
# Includes vendored OpenCASCADE and WebAssembly build targets

CXX := g++
CC := gcc
AR := ar
LD := bfd
PREFIX ?= /usr/local

# Vendor paths
VENDOR_DIR := $(CURDIR)/vendor
OCCT_SRC := $(VENDOR_DIR)/OCCT
OCCT_BUILD := $(VENDOR_DIR)/occt-build
OCCT_INSTALL := $(VENDOR_DIR)/occt-install
OCCT_BUILD_WASM := $(VENDOR_DIR)/occt-build-wasm
OCCT_INSTALL_WASM := $(VENDOR_DIR)/occt-install-wasm

# Build directories
BUILD_DIR := build
WASM_BUILD_DIR := build-wasm

# Compiler flags
CFLAGS := -Wall -Wextra -Wpedantic -fPIC -flto \
          -ffunction-sections -fdata-sections \
          -fstack-protector-all -D_FORTIFY_SOURCE=3 \
          -I . -Os -mtune=native

# OCCT libraries needed by ccad
OCCT_LIBS := -lTKDESTEP -lTKDESTL -lTKDEIGES -lTKDEVRML -lTKRWMesh -lTKDE \
	-lTKXCAF -lTKCAF -lTKLCAF -lTKCDF -lTKExpress \
	-lTKXSBase -lTKV3d -lTKService \
	-lTKOffset -lTKFillet -lTKFeat -lTKBO -lTKBool -lTKShHealing \
	-lTKMesh -lTKTopAlgo -lTKBRep -lTKGeomAlgo -lTKGeomBase \
	-lTKG3d -lTKG2d -lTKPrim -lTKMath -lTKernel

# Choose OCCT installation (system or vendored)
OCCT_AVAILABLE := $(shell test -d $(OCCT_INSTALL)/lib && echo "yes" || echo "no")
ifeq ($(OCCT_AVAILABLE),yes)
    # Use vendored OCCT
    CFLAGS += -I$(OCCT_INSTALL)/include/opencascade
    CLIBS := -L$(OCCT_INSTALL)/lib -Wl,-Bstatic $(OCCT_LIBS) -Wl,-Bdynamic -lstdc++ -lm -lpthread
else
    # Use system OCCT
    CFLAGS += -I/usr/local/include/opencascade
    CLIBS := -L/usr/local/lib -Wl,-Bstatic $(OCCT_LIBS) -Wl,-Bdynamic -lstdc++ -lm -lpthread
endif

CEXE := -Wl,-gc-sections,-s $(CLIBS) -fuse-ld=$(LD)
LDFLAGS := -fuse-ld=$(LD) $(CLIBS)

# Architecture-specific flags
ARCH ?= $(shell arch)
ifeq ($(ARCH),x86_64)
    CFLAGS += -march=native
endif
ifeq ($(ARCH),aarch64)
    CFLAGS += -march=armv8-a
endif

# Emscripten detection
EMSDK ?= $(HOME)/emsdk
EMCMAKE := $(EMSDK)/upstream/emscripten/emcmake
EMMAKE := $(EMSDK)/upstream/emscripten/emmake
NODE := $(shell which node 2>/dev/null || echo $(EMSDK)/node/*/bin/node | head -1)

.PHONY: all deps deps-wasm wasm wasm-quick clean clean-deps clean-wasm check install uninstall format help

# Default target
all: $(BUILD_DIR)/libccad.so $(BUILD_DIR)/libccad.a

help:
	@echo "ccad Build System"
	@echo ""
	@echo "Main targets:"
	@echo "  all              - Build native shared and static libraries (default)"
	@echo "  deps             - Build vendored OpenCASCADE for native"
	@echo "  wasm             - Build WebAssembly module (requires deps-wasm first)"
	@echo "  deps-wasm        - Build vendored OpenCASCADE for WebAssembly"
	@echo "  wasm-quick       - Quick WASM rebuild (only ccad, reuses OCCT libs)"
	@echo "  check            - Run tests"
	@echo "  install          - Install to PREFIX (default: /usr/local)"
	@echo "  clean            - Clean build artifacts"
	@echo "  clean-deps       - Clean OCCT build"
	@echo ""
	@echo "Requirements:"
	@echo "  For WASM: source $(EMSDK)/emsdk_env.sh"
	@echo ""
	@echo "Quick start:"
	@echo "  make deps        # Build OCCT (once, ~10 min)"
	@echo "  make             # Build ccad (~30 sec)"
	@echo "  make check       # Run tests"
	@echo ""
	@echo "For WASM:"
	@echo "  source ~/emsdk/emsdk_env.sh"
	@echo "  make deps-wasm   # Build OCCT for WASM (once, ~30 min)"
	@echo "  make wasm        # Build ccad WASM (~2 min)"

# ============================================================================
# Native Build
# ============================================================================

$(BUILD_DIR)/libccad.so: $(BUILD_DIR)/ccad.o $(BUILD_DIR)/ccad_c.o
	$(CXX) -shared -o $@ $^ $(LDFLAGS)

$(BUILD_DIR)/libccad.a: $(BUILD_DIR)/ccad.o $(BUILD_DIR)/ccad_c.o
	$(AR) rcs $@ $^

$(BUILD_DIR)/ccad.o: ccad.cpp ccad.hpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) -c $(CFLAGS) $< -o $@

$(BUILD_DIR)/ccad_c.o: ccad_c.cpp ccad.h ccad.hpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) -c $(CFLAGS) $< -o $@

# ============================================================================
# Dependencies: Build OpenCASCADE (Native)
# ============================================================================

deps: $(OCCT_INSTALL)/lib/libTKernel.a
	@echo "✓ OpenCASCADE built and installed to $(OCCT_INSTALL)"

$(OCCT_INSTALL)/lib/libTKernel.a:
	@echo "=== Building OpenCASCADE (Native) ==="
	@echo "This will take ~10 minutes on a modern system..."
	@mkdir -p $(OCCT_BUILD)
	cd $(OCCT_BUILD) && cmake \
		-DCMAKE_BUILD_TYPE=Release \
		-DBUILD_LIBRARY_TYPE=Static \
		-DCMAKE_INSTALL_PREFIX=$(OCCT_INSTALL) \
		-DCMAKE_CXX_FLAGS="-Os -flto -fomit-frame-pointer" \
		-DCMAKE_C_FLAGS="-Os -flto -fomit-frame-pointer" \
		-DCMAKE_AR=$$(which gcc-ar) \
		-DCMAKE_RANLIB=$$(which gcc-ranlib) \
		-DBUILD_MODULE_Draw=OFF \
		-DBUILD_MODULE_Visualization=OFF \
		-DBUILD_MODULE_ApplicationFramework=ON \
		-DBUILD_MODULE_DataExchange=ON \
		-DBUILD_MODULE_FoundationClasses=ON \
		-DBUILD_MODULE_ModelingAlgorithms=ON \
		-DBUILD_MODULE_ModelingData=ON \
		-DUSE_FREETYPE=OFF \
		-DUSE_TCL=OFF \
		-DUSE_TK=OFF \
		-DUSE_XLIB=OFF \
		-DUSE_GLES2=OFF \
		-DUSE_VTK=OFF \
		-DUSE_FFMPEG=OFF \
		$(OCCT_SRC)
	cd $(OCCT_BUILD) && $(MAKE) -j$$(nproc)
	cd $(OCCT_BUILD) && $(MAKE) install
	@echo ""
	@echo "✓ OpenCASCADE built successfully!"
	@echo "  Location: $(OCCT_INSTALL)"
	@echo "  Libraries: $$(ls $(OCCT_INSTALL)/lib/*.a 2>/dev/null | wc -l) static libraries"

# ============================================================================
# Dependencies: Build OpenCASCADE (WebAssembly)
# ============================================================================

deps-wasm: check-emsdk $(OCCT_INSTALL_WASM)/lib/libTKernel.a
	@echo "✓ OpenCASCADE WASM built and installed to $(OCCT_INSTALL_WASM)"

$(OCCT_INSTALL_WASM)/lib/libTKernel.a:
	@echo "=== Building OpenCASCADE (WebAssembly) ==="
	@echo "This will take ~30 minutes on a modern system..."
	@mkdir -p $(OCCT_BUILD_WASM)
	cd $(OCCT_BUILD_WASM) && \
	$(EMCMAKE) cmake \
		-DCMAKE_BUILD_TYPE=Release \
		-DBUILD_LIBRARY_TYPE=Static \
		-DCMAKE_INSTALL_PREFIX=$(OCCT_INSTALL_WASM) \
		-DCMAKE_CXX_FLAGS="-Os -flto" \
		-DCMAKE_C_FLAGS="-Os -flto" \
		-DCMAKE_AR=$$(which emar) \
		-DCMAKE_RANLIB=$$(which emranlib) \
		-DBUILD_MODULE_Draw=OFF \
		-DBUILD_MODULE_Visualization=OFF \
		-DBUILD_MODULE_ApplicationFramework=ON \
		-DBUILD_MODULE_DataExchange=ON \
		-DBUILD_MODULE_FoundationClasses=ON \
		-DBUILD_MODULE_ModelingAlgorithms=ON \
		-DBUILD_MODULE_ModelingData=ON \
		-DUSE_FREETYPE=OFF \
		-DUSE_TCL=OFF \
		-DUSE_TK=OFF \
		-DUSE_XLIB=OFF \
		-DUSE_GLES2=OFF \
		-DUSE_VTK=OFF \
		-DUSE_FFMPEG=OFF \
		$(OCCT_SRC)
	cd $(OCCT_BUILD_WASM) && $(EMMAKE) make -j$$(nproc)
	cd $(OCCT_BUILD_WASM) && $(EMMAKE) make install
	@echo ""
	@echo "✓ OpenCASCADE WASM built successfully!"
	@echo "  Location: $(OCCT_INSTALL_WASM)"
	@echo "  Libraries: $$(ls $(OCCT_INSTALL_WASM)/lib/*.a 2>/dev/null | wc -l) static libraries"

check-emsdk:
	@if [ -z "$$EMSDK" ]; then \
		echo "Error: Emscripten not found. Please run:"; \
		echo "  source $(EMSDK)/emsdk_env.sh"; \
		exit 1; \
	fi
	@echo "✓ Emscripten found: $$EMSDK"

# ============================================================================
# WebAssembly Build
# ============================================================================

wasm: deps-wasm $(WASM_BUILD_DIR)/libccad.wasm
	@echo ""
	@echo "✓ WASM build complete!"
	@echo "  Output: $(WASM_BUILD_DIR)/libccad.js"
	@echo "  Output: $(WASM_BUILD_DIR)/libccad.wasm"
	@echo ""
	@echo "Test with: node wasm/test.mjs"

$(WASM_BUILD_DIR)/libccad.wasm: $(WASM_BUILD_DIR)/ccad.o $(WASM_BUILD_DIR)/ccad_c.o
	@echo "=== Linking ccad WASM module ==="
	./wasm/build.sh

$(WASM_BUILD_DIR)/ccad.o: ccad.cpp ccad.hpp
	@mkdir -p $(WASM_BUILD_DIR)
	em++ -c ccad.cpp \
		-I . -I $(OCCT_INSTALL_WASM)/include/opencascade \
		-Os -flto -std=c++17 \
		-o $@

$(WASM_BUILD_DIR)/ccad_c.o: ccad_c.cpp ccad.h ccad.hpp
	@mkdir -p $(WASM_BUILD_DIR)
	em++ -c ccad_c.cpp \
		-I . -I $(OCCT_INSTALL_WASM)/include/opencascade \
		-Os -flto -std=c++17 \
		-o $@

# Quick WASM rebuild (only recompiles ccad, reuses OCCT libs)
wasm-quick: check-emsdk $(WASM_BUILD_DIR)/ccad.o $(WASM_BUILD_DIR)/ccad_c.o
	@echo "=== Quick WASM rebuild ==="
	./wasm/build.sh
	@echo "✓ WASM rebuilt in ~2 minutes"

# ============================================================================
# Tests
# ============================================================================

$(BUILD_DIR)/test_box: test/test_box.c $(BUILD_DIR)/libccad.a
	$(CC) -o $@ $^ -std=c11 $(CFLAGS) $(CEXE)

$(BUILD_DIR)/test_read: test/test_read.c $(BUILD_DIR)/libccad.a
	$(CC) -o $@ $^ -std=c11 $(CFLAGS) $(CEXE)

$(BUILD_DIR)/test_loft: test/test_loft.c $(BUILD_DIR)/libccad.a
	$(CC) -o $@ $^ -std=c11 $(CFLAGS) $(CEXE)

$(BUILD_DIR)/test_basic: test/test_basic.c $(BUILD_DIR)/libccad.a
	$(CC) -o $@ $^ -std=c11 $(CFLAGS) $(CEXE)

check: $(BUILD_DIR)/test_basic $(BUILD_DIR)/test_box $(BUILD_DIR)/test_loft $(BUILD_DIR)/test_read
	@echo "Running native tests..."
	./$(BUILD_DIR)/test_box
	./$(BUILD_DIR)/test_loft
	./$(BUILD_DIR)/test_basic
	./$(BUILD_DIR)/test_read
	@echo "✓ All tests passed"

check-wasm: wasm
	@echo "Running WASM test..."
	$(NODE) wasm/test.mjs
	@echo "✓ WASM test passed"

# ============================================================================
# Installation
# ============================================================================

install: all
	mkdir -p $(PREFIX)/lib
	mkdir -p $(PREFIX)/include
	mkdir -p $(PREFIX)/lib/pkgconfig
	install -m 0644 $(BUILD_DIR)/libccad.so $(PREFIX)/lib/
	install -m 0644 $(BUILD_DIR)/libccad.a $(PREFIX)/lib/
	install -m 0644 ccad.h $(PREFIX)/include/
	install -m 0644 ccad.pc $(PREFIX)/lib/pkgconfig
	sudo ldconfig

uninstall:
	rm -f $(PREFIX)/lib/libccad.so
	rm -f $(PREFIX)/lib/libccad.a
	rm -f $(PREFIX)/include/ccad.h
	rm -f $(PREFIX)/lib/pkgconfig/ccad.pc
	sudo ldconfig

# ============================================================================
# Cleanup
# ============================================================================

clean:
	rm -rf $(BUILD_DIR) $(WASM_BUILD_DIR)
	rm -f loft.stl box.iges box.step box.stl box.obj
	rm -f *.stl *.step

clean-deps:
	rm -rf $(OCCT_BUILD) $(OCCT_INSTALL)
	@echo "✓ Cleaned native OCCT build"

clean-wasm:
	rm -rf $(WASM_BUILD_DIR) $(OCCT_BUILD_WASM) $(OCCT_INSTALL_WASM)
	@echo "✓ Cleaned WASM build"

clean-all: clean clean-deps clean-wasm
	@echo "✓ Cleaned everything"

# ============================================================================
# Development
# ============================================================================

format:
	clang-format -style=file -i $$(find . -type f \( -name '*.c' -o -name '*.h' -o -name '*.cpp' -o -name '*.hpp' \))

compile_commands.json: Makefile ccad.cpp ccad_c.cpp
	@echo '[' > $@
	@echo '{"directory":"$(PWD)","command":"$(CXX) -c $(CFLAGS) ccad.cpp -o $(BUILD_DIR)/ccad.o","file":"ccad.cpp"},' >> $@
	@echo '{"directory":"$(PWD)","command":"$(CXX) -c $(CFLAGS) ccad_c.cpp -o $(BUILD_DIR)/ccad_c.o","file":"ccad_c.cpp"}' >> $@
	@echo ']' >> $@
