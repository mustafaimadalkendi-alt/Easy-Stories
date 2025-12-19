# Umfeld / Small Devices / Cross Compilation for RPI on macOS

the following creates a cross compilation setup for *Umfeld ROCKNIX SDK* on macOS with Homebrew.

1. Download Umfeld ROCKNIX SDK And Set `SYSROOT`
2. Setup Cross Compiler And `SYSROOT`
3. Minimal Tests for C/C++
4. Minimal CMake Toolchain Test

## Download Umfeld ROCKNIX SDK And Set `SYSROOT`

download [*Umfeld ROCKNIX SDK*](http://dm-hb.de/umfeld-rocknix-sdk) and set `SYSROOT` environment variable. the following commands assume that the SDK was downloaded into `$HOME/Downloads` and will extract `SYSROOT` into `/tmp`:

```sh
export SYSROOT="/tmp/umfeld-rpios-sdk_2025.12-trixie-arm64-sysroot"
mkdir -p "$SYSROOT"
tar -xzf "$HOME/Downloads/umfeld-rpios-sdk_2025.12-trixie-arm64-sysroot.tar.gz" -C "$SYSROOT"
# note, SYSROOT needs to be set for all following scripts:
export PKG_CONFIG_SYSROOT_DIR="$SYSROOT"
export PKG_CONFIG_LIBDIR="$SYSROOT/usr/lib/aarch64-linux-gnu/pkgconfig:$SYSROOT/usr/lib/pkgconfig:$SYSROOT/usr/share/pkgconfig"
```

## Setup Cross Compiler And `SYSROOT`

setup cross compiler for `aarch64` and `SYSROOT`. this only needs to happen once:

```sh
# install cross compiler
brew tap messense/macos-cross-toolchains
brew install aarch64-unknown-linux-gnu
brew install lld
```

## Minimal Tests for C/C++

compile minimal test for `C`:

```sh
export LLD_BINARIES="$(brew --prefix lld)/bin" # usually `/opt/homebrew/opt/lld/bin`

cat > /tmp/hello.c <<'EOF'
#include <stdio.h>
int main(){ puts("hello world C"); return 0; }
EOF

aarch64-unknown-linux-gnu-gcc --sysroot="$SYSROOT" \
  -isystem "$SYSROOT/usr/include/aarch64-linux-gnu" \
  -B"$SYSROOT/usr/lib/aarch64-linux-gnu" \
  -B"$LLD_BINARIES" -fuse-ld=lld \
  -Wl,--sysroot="$SYSROOT" \
  -L"$SYSROOT/usr/lib/aarch64-linux-gnu" \
  -static-libgcc \
  /tmp/hello.c -o /tmp/hello.aarch64

aarch64-unknown-linux-gnu-readelf -l /tmp/hello.aarch64 | grep interpreter
# expected:
#     [Requesting program interpreter: /lib/ld-linux-aarch64.so.1]
```

compile minimal test for `C++`:

```sh
export LLD_BINARIES="$(brew --prefix lld)/bin" # usually `/opt/homebrew/opt/lld/bin`

cat > /tmp/hello.cpp <<'EOF'
#include <cstdio>
int main(){ std::puts("hello world C++"); return 0; }
EOF

TOOLCHAIN_LIBDIR="$(dirname "$(aarch64-unknown-linux-gnu-g++ -print-file-name=libstdc++.a)")"
aarch64-unknown-linux-gnu-g++ --sysroot="$SYSROOT" \
  -isystem "$SYSROOT/usr/include/aarch64-linux-gnu" \
  -B"$SYSROOT/usr/lib/aarch64-linux-gnu" \
  -B"$LLD_BINARIES" -fuse-ld=lld \
  -Wl,--sysroot="$SYSROOT" \
  -L"$TOOLCHAIN_LIBDIR" \
  -static-libgcc -static-libstdc++ \
  /tmp/hello.cpp -o /tmp/hello.aarch64

aarch64-unknown-linux-gnu-readelf -d /tmp/hello.aarch64 | grep NEEDED
# expected:
#0x0000000000000001 (NEEDED)             Shared library: [libm.so.6]
#0x0000000000000001 (NEEDED)             Shared library: [libc.so.6]
```

## Minimal CMake Toolchain Test

```
hello-world-sdl3/
  CMakeLists.txt
  toolchain-rocknix-aarch64.cmake
  main.cpp
```

```sh
export PKG_CONFIG_SYSROOT_DIR="$SYSROOT"
#export PKG_CONFIG_LIBDIR="$SYSROOT/usr/lib/pkgconfig:$SYSROOT/usr/share/pkgconfig"
export PKG_CONFIG_LIBDIR="$SYSROOT/usr/lib/pkgconfig:$SYSROOT/usr/lib/aarch64-linux-gnu/pkgconfig:$SYSROOT/usr/share/pkgconfig"

mkdir -p /tmp/hello-world-sdl3

cat > /tmp/hello-world-sdl3/CMakeLists.txt <<'EOF'
cmake_minimum_required(VERSION 3.20)

project(hello-world-sdl3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(hello-world-sdl3 main.cpp)

find_package(SDL3 CONFIG QUIET)
if(SDL3_FOUND)
  target_link_libraries(hello-world-sdl3 PRIVATE SDL3::SDL3)
else()
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)
  target_link_libraries(hello-world-sdl3 PRIVATE PkgConfig::SDL3)
endif()
EOF

cat > /tmp/hello-world-sdl3/toolchain-rpios-aarch64.cmake <<'EOF'
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

if(NOT DEFINED CMAKE_SYSROOT)
  message(FATAL_ERROR "CMAKE_SYSROOT is not set. configure with -DCMAKE_SYSROOT=/path/to/sysroot")
endif()

find_program(_LD_LLD NAMES ld.lld REQUIRED)
get_filename_component(_lld_bin "${_LD_LLD}" DIRECTORY)

if(NOT EXISTS "${_lld_bin}/ld.lld")
  message(FATAL_ERROR "found ld.lld but bin dir does not contain ld.lld: ${_lld_bin}")
endif()

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_C_COMPILER   aarch64-unknown-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-unknown-linux-gnu-g++)

# Debian / RPi OS multiarch dirs
set(_multiarch_inc "${CMAKE_SYSROOT}/usr/include/aarch64-linux-gnu")
set(_multiarch_lib "${CMAKE_SYSROOT}/usr/lib/aarch64-linux-gnu")

if(NOT EXISTS "${_multiarch_inc}")
  message(FATAL_ERROR "missing multiarch include dir: ${_multiarch_inc}")
endif()

if(NOT EXISTS "${_multiarch_lib}")
  message(FATAL_ERROR "missing multiarch lib dir: ${_multiarch_lib}")
endif()

# make GCC drive lld, and teach it Debian multiarch paths
set(CMAKE_C_FLAGS_INIT
  "-isystem \"${_multiarch_inc}\" -B\"${_multiarch_lib}\" -B\"${_lld_bin}\" -fuse-ld=lld"
)
set(CMAKE_CXX_FLAGS_INIT
  "-isystem \"${_multiarch_inc}\" -B\"${_multiarch_lib}\" -B\"${_lld_bin}\" -fuse-ld=lld"
)

# find libstdc++.a inside the toolchain sysroot and add its directory
execute_process(
  COMMAND "${CMAKE_CXX_COMPILER}" -print-file-name=libstdc++.a
  OUTPUT_VARIABLE _libstdcpp_a
  OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(_libstdcpp_a STREQUAL "libstdc++.a" OR _libstdcpp_a STREQUAL "")
  message(FATAL_ERROR "Could not locate libstdc++.a via ${CMAKE_CXX_COMPILER}")
endif()

get_filename_component(TOOLCHAIN_LIBDIR "${_libstdcpp_a}" DIRECTORY)

# keep glibc dynamic, but avoid shipping libgcc/libstdc++
# also forward sysroot to lld and add Debian multiarch lib dir explicitly
set(CMAKE_EXE_LINKER_FLAGS_INIT
  "-Wl,--sysroot=\"${CMAKE_SYSROOT}\" -L\"${_multiarch_lib}\" -static-libgcc -static-libstdc++ -L\"${TOOLCHAIN_LIBDIR}\""
)

set(CMAKE_FIND_ROOT_PATH "${CMAKE_SYSROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

list(APPEND CMAKE_PREFIX_PATH
  "${CMAKE_SYSROOT}/usr"
  "${CMAKE_SYSROOT}/usr/local"
)
EOF

cat > /tmp/hello-world-sdl3/main.cpp <<'EOF'
#include <SDL3/SDL.h>
#include <cstdio>

int main(int argc, char** argv)
{
  (void)argc;
  (void)argv;

  if(SDL_Init(SDL_INIT_VIDEO) != 0) {
    std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
    return 1;
  }

  std::puts("hello (SDL3)");
  SDL_Quit();
  return 0;
}
EOF

rm -rf /tmp/hello-world-sdl3/build-aarch64
cmake -S /tmp/hello-world-sdl3 -B /tmp/hello-world-sdl3/build-aarch64 \
  -DCMAKE_TOOLCHAIN_FILE=/tmp/hello-world-sdl3/toolchain-rocknix-aarch64.cmake \
  -DCMAKE_SYSROOT="$SYSROOT"
cmake --build /tmp/hello-world-sdl3/build-aarch64 -j
file /tmp/hello-world-sdl3/build-aarch64/hello-world-sdl3
aarch64-unknown-linux-gnu-readelf -d /tmp/hello-world-sdl3/build-aarch64/hello-world-sdl3 | grep NEEDED
# expected:
#0x0000000000000001 (NEEDED)             Shared library: [libSDL3.so.0]
#0x0000000000000001 (NEEDED)             Shared library: [libm.so.6]
#0x0000000000000001 (NEEDED)             Shared library: [libc.so.6]
```
