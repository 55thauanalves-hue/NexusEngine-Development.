CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iengine/include

CORE_SRCS = \
	engine/src/logger.cpp \
	engine/src/resource_manager.cpp \
	engine/src/scene.cpp \
	engine/src/character.cpp \
	engine/src/physics.cpp \
	engine/src/mesh.cpp \
	engine/src/gltf_loader.cpp \
	engine/src/image_loader.cpp \
	engine/src/skeleton_animator.cpp \
	engine/src/terrain.cpp \
	engine/src/world_builder.cpp \
	engine/src/camera.cpp \
	engine/src/software_preview.cpp \
	engine/src/vulkan_renderer.cpp \
	engine/src/local_http.cpp \
	engine/src/nexus_ai.cpp \
	engine/src/editor_cli.cpp \
	engine/src/editor_state.cpp \
	engine/src/editor_shell.cpp \
	engine/src/viewport_picker.cpp \
	engine/src/ai_editor_bridge.cpp \
	engine/src/touch_controls.cpp

.PHONY: all demo test clean

all: build/nexus_demo build/nexus_tests

build:
	mkdir -p build

build/nexus_demo: $(CORE_SRCS) examples/physics_demo.cpp | build
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) examples/physics_demo.cpp -o build/nexus_demo

build/nexus_tests: $(CORE_SRCS) tests/nexus_tests.cpp | build
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) tests/nexus_tests.cpp -o build/nexus_tests

demo: build/nexus_demo
	./build/nexus_demo

test: build/nexus_tests
	./build/nexus_tests

clean:
	rm -rf build nexus_17_preview.ppm nexus_10_demo.nxscene
