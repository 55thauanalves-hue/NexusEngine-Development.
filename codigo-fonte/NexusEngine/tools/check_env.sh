#!/usr/bin/env bash
set -u
echo "=== NEXUS ENGINE 1.7 Environment Diagnostic ==="
check_cmd() {
  if command -v "$1" >/dev/null 2>&1; then
    echo "[OK]      cmd: $1 ($(command -v "$1"))"
  else
    echo "[MISSING] cmd: $1"
  fi
}
check_hdr() {
  if [ -f "$1" ]; then
    echo "[OK]      hdr: $1"
  else
    echo "[MISSING] hdr: $1"
  fi
}
check_cmd g++
check_cmd cmake
check_cmd ninja
check_cmd glslangValidator
check_cmd vulkaninfo
check_hdr /usr/include/SDL2/SDL.h
check_hdr /usr/include/vulkan/vulkan.h
check_hdr third_party/imgui/imgui.h
check_hdr third_party/tinygltf/tiny_gltf.h
check_hdr third_party/stb_image.h
check_hdr third_party/miniaudio.h
if [ -n "${ANDROID_NDK:-}" ] || [ -n "${ANDROID_NDK_HOME:-}" ]; then
  echo "[OK]      env: ANDROID_NDK set"
else
  echo "[MISSING] env: ANDROID_NDK / ANDROID_NDK_HOME"
fi
