#!/bin/sh
#
# Use this script to run your program LOCALLY.
#
# Note: Changing this script WILL NOT affect how CodeCrafters runs your program.
#
# Learn more: https://codecrafters.io/program-interface

cd "$(dirname "$0")" # Ensure compile steps are run within the repository directory

# Build using CMake (CMakeLists.txt already includes zlib via find_package and target_link_libraries)
# Only use vcpkg if VCPKG_ROOT is set and the toolchain file exists, otherwise unset it
if [ -n "$VCPKG_ROOT" ]; then
  if [ ! -f "${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" ]; then
    # VCPKG_ROOT is set but invalid, unset it to avoid CMake errors
    unset VCPKG_ROOT
  fi
fi

# Try CMake first
if command -v cmake >/dev/null 2>&1 && command -v make >/dev/null 2>&1; then
  set +e  # Temporarily disable exit on error for CMake check
  
  if [ -n "$VCPKG_ROOT" ]; then
    cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE="${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" -DCMAKE_C_COMPILER=clang -DCMAKE_MAKE_PROGRAM=make >/dev/null 2>&1
  else
    cmake -B build -S . -DCMAKE_C_COMPILER=clang -DCMAKE_MAKE_PROGRAM=make >/dev/null 2>&1
  fi
  
  if [ $? -eq 0 ] && cmake --build ./build >/dev/null 2>&1; then
    set -e
    exec ./build/http-server "$@"
  fi
  set -e
  echo "CMake build failed, falling back to direct compilation..." >&2
fi

# Fallback to direct gcc/clang compilation with zlib
set -e  # Exit early if any commands fail
mkdir -p build
if command -v clang >/dev/null 2>&1; then
  clang -o build/http-server src/main.c -lz
elif command -v gcc >/dev/null 2>&1; then
  gcc -o build/http-server src/main.c -lz
else
  echo "Error: No C compiler found (clang or gcc)" >&2
  exit 1
fi

exec ./build/http-server "$@"
