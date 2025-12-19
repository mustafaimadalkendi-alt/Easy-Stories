# Umfeld / Small Devices / Cross Compilation for ROCKNIX on macOS

this article describes how to create a cross compilation setup for *Umfeld ROCKNIX SDK* on macOS ( with Homebrew ).

1. Download Umfeld ROCKNIX SDK And Set `SYSROOT`
2. Setup Cross Compiler And `SYSROOT`
3. Minimal Tests for C/C++
4. Minimal CMake Toolchain Test

## Download Umfeld ROCKNIX SDK And Set `SYSROOT`

download [*Umfeld ROCKNIX SDK*](http://dm-hb.de/umfeld-rocknix-sdk) and set `SYSROOT` environment variable. the following commands assume that the SDK was downloaded into `$HOME/Downloads` and will extract `SYSROOT` into `/tmp`:

```sh
export SYSROOT="/tmp/umfeld-rocknix-sdk_2025.12-sysroot"
mkdir -p "$SYSROOT"
tar -xzf "$HOME/Downloads/umfeld-rocknix-sdk_2025.12-sysroot.tar.gz" -C "$SYSROOT"
# note, SYSROOT needs to be set for all following scripts:
```

## Setup Cross Compiler And `SYSROOT`

setup cross compiler for `aarch64` and `SYSROOT`. this only needs to happen once:

```sh
# install cross compiler
brew tap messense/macos-cross-toolchains
brew install aarch64-unknown-linux-gnu
brew install lld

# make sysroot compatible with `/lib` loader expectation # TODO seems to be un necessary
#mkdir -p "$SYSROOT/lib" "$SYSROOT/lib64"
#ln -sf ../usr/lib/ld-linux-aarch64.so.1 "$SYSROOT/lib/ld-linux-aarch64.so.1"
#ln -sf ../usr/lib "$SYSROOT/lib/aarch64-linux-gnu"
#ln -sf ../usr/lib "$SYSROOT/lib64/aarch64-linux-gnu"
```

## Minimal Tests for C/C++

compile minimal test for `C`:

```sh
export LLD_BINARIES="$(brew --prefix lld)/bin" # usually `/opt/homebrew/opt/lld/bin`

cat > /tmp/hello.c <<'EOF'
#include <stdio.h>
int main(){ puts("hello ROCKNIX C"); return 0; }
EOF

aarch64-unknown-linux-gnu-gcc --sysroot="$SYSROOT" \
  -B"$LLD_BINARIES" -fuse-ld=lld -static-libgcc \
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
int main(){ std::puts("hello ROCKNIX C++"); return 0; }
EOF

TOOLCHAIN_LIBDIR="$(dirname "$(aarch64-unknown-linux-gnu-g++ -print-file-name=libstdc++.a)")"
aarch64-unknown-linux-gnu-g++ --sysroot="$SYSROOT" \
  -B"$LLD_BINARIES" -fuse-ld=lld \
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

rm -rf /tmp/hello-world-sdl3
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

cat > /tmp/hello-world-sdl3/toolchain-rocknix-aarch64.cmake <<'EOF'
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

# make GCC drive lld, but keep GCC's default startup / lib search
set(CMAKE_C_FLAGS_INIT   "-B\"${_lld_bin}\" -fuse-ld=lld")
set(CMAKE_CXX_FLAGS_INIT "-B\"${_lld_bin}\" -fuse-ld=lld")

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
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static-libgcc -static-libstdc++ -L\"${TOOLCHAIN_LIBDIR}\"")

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

## Minimal Umfeld Test

```
hello-world-umfeld/
  CMakeLists.txt
  toolchain-rocknix-aarch64.cmake
  main.cpp
```

```sh
export PKG_CONFIG_SYSROOT_DIR="$SYSROOT"
export PKG_CONFIG_LIBDIR="$SYSROOT/usr/lib/pkgconfig:$SYSROOT/usr/share/pkgconfig"
export PKG_CONFIG_DIR=

rm -rf /tmp/hello-world-sdl3
mkdir -p /tmp/hello-world-umfeld

cat > /tmp/hello-world-umfeld/CMakeLists.txt << EOF
cmake_minimum_required(VERSION 3.12)

project(hello-world-umfeld)
set(UMFELD_PATH "$UMFELD_PATH") # set path to umfeld library

# --------- no need to change anything below this line ---------

set(CMAKE_CXX_STANDARD 17)  
set(CMAKE_CXX_STANDARD_REQUIRED ON)  

include_directories(".")  
file(GLOB SOURCE_FILES "*.cpp")  
add_executable(\${PROJECT_NAME} \${SOURCE_FILES})

set(UMFELD_OPENGL_VERSION "OPENGL_ES_3_0")
add_subdirectory(\${UMFELD_PATH} \${CMAKE_BINARY_DIR}/umfeld-lib-\${PROJECT_NAME})  
add_umfeld_libs()
EOF

cat > /tmp/hello-world-umfeld/toolchain-rocknix-aarch64.cmake <<'EOF'
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

if(NOT DEFINED CMAKE_SYSROOT)
  message(FATAL_ERROR "CMAKE_SYSROOT is not set. configure with -DCMAKE_SYSROOT=/path/to/sysroot")
endif()

# make lld actually use the target sysroot when resolving -lxxx
set(_SYSROOT_LIBDIR "${CMAKE_SYSROOT}/usr/lib")

# for plain ELF link, lld needs an explicit --sysroot (GCC's --sysroot is not always enough)
string(APPEND CMAKE_EXE_LINKER_FLAGS_INIT " -Wl,--sysroot=${CMAKE_SYSROOT}")
string(APPEND CMAKE_SHARED_LINKER_FLAGS_INIT " -Wl,--sysroot=${CMAKE_SYSROOT}")
string(APPEND CMAKE_MODULE_LINKER_FLAGS_INIT " -Wl,--sysroot=${CMAKE_SYSROOT}")

# ensure target libs are on the search path for the final app link
string(APPEND CMAKE_EXE_LINKER_FLAGS_INIT " -L${_SYSROOT_LIBDIR} -Wl,-rpath-link,${_SYSROOT_LIBDIR}")

find_program(_LD_LLD NAMES ld.lld REQUIRED)
get_filename_component(_lld_bin "${_LD_LLD}" DIRECTORY)

if(NOT EXISTS "${_lld_bin}/ld.lld")
  message(FATAL_ERROR "found ld.lld but bin dir does not contain ld.lld: ${_lld_bin}")
endif()

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_C_COMPILER   aarch64-unknown-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-unknown-linux-gnu-g++)

# make GCC drive lld, but keep GCC's default startup / lib search
set(CMAKE_C_FLAGS_INIT   "-B\"${_lld_bin}\" -fuse-ld=lld")
set(CMAKE_CXX_FLAGS_INIT "-B\"${_lld_bin}\" -fuse-ld=lld")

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
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static-libgcc -static-libstdc++ -L\"${TOOLCHAIN_LIBDIR}\"")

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

cat > /tmp/hello-world-umfeld/main.cpp <<'EOF'
#include "Umfeld.h"

using namespace umfeld;

const color_t light_green = color(171, 255, 0);
const color_t soft_red    = color(255, 63, 89);

void settings() {
    size(480, 320);
}

void setup() {
    strokeWeight(8);
    noStroke();
}

void draw() {
    background(216);
    const float size = 20.0;
    const float x    = width / 2.0;
    const float y    = height / 2.0;
    fill(soft_red);
    circle(x - size * 2.2f, y + size, size);
    fill(light_green);
    circle(x - size + random(-10, 10), y + size + random(-10, 10), size);
}
EOF

rm -rf /tmp/hello-world-umfeld/build-aarch64
cmake -S /tmp/hello-world-umfeld -B /tmp/hello-world-umfeld/build-aarch64 \
  -DCMAKE_TOOLCHAIN_FILE=/tmp/hello-world-umfeld/toolchain-rocknix-aarch64.cmake \
  -DCMAKE_SYSROOT="$SYSROOT"
cmake --build /tmp/hello-world-umfeld/build-aarch64 -j
file /tmp/hello-world-umfeld/build-aarch64/hello-world-umfeld
aarch64-unknown-linux-gnu-readelf -d /tmp/hello-world-umfeld/build-aarch64/hello-world-umfeld | grep NEEDED
# expected:
#0x0000000000000001 (NEEDED)             Shared library: [libcurl.so.4]
#0x0000000000000001 (NEEDED)             Shared library: [libSDL3.so.0]
#0x0000000000000001 (NEEDED)             Shared library: [libfreetype.so.6]
#0x0000000000000001 (NEEDED)             Shared library: [libharfbuzz.so.0]
#0x0000000000000001 (NEEDED)             Shared library: [libGLX.so.0]
#0x0000000000000001 (NEEDED)             Shared library: [libOpenGL.so.0]
#0x0000000000000001 (NEEDED)             Shared library: [libportaudio.so]
#0x0000000000000001 (NEEDED)             Shared library: [libasound.so.2]
#0x0000000000000001 (NEEDED)             Shared library: [libcairo.so.2]
#0x0000000000000001 (NEEDED)             Shared library: [libncursesw.so.6]
#0x0000000000000001 (NEEDED)             Shared library: [libtinfow.so.6]
#0x0000000000000001 (NEEDED)             Shared library: [libswscale.so.7]
#0x0000000000000001 (NEEDED)             Shared library: [libavdevice.so.60]
#0x0000000000000001 (NEEDED)             Shared library: [libavformat.so.60]
#0x0000000000000001 (NEEDED)             Shared library: [libavcodec.so.60]
#0x0000000000000001 (NEEDED)             Shared library: [libswresample.so.4]
#0x0000000000000001 (NEEDED)             Shared library: [libavutil.so.58]
#0x0000000000000001 (NEEDED)             Shared library: [librtmidi.so.7]
#0x0000000000000001 (NEEDED)             Shared library: [libm.so.6]
#0x0000000000000001 (NEEDED)             Shared library: [libc.so.6]
```

upload binary with:

```sh
export HANDHELD_IP=192.168.178.15
scp /tmp/hello-world-umfeld/build-aarch64/hello-world-umfeld root@$HANDHELD_IP:/roms/ports/
```

execute binary via ssh ( recommended for development ) or build a PortMaster package.

PS ( `aarch64-unknown-linux-gnu-strip --strip-unneeded build-aarch64/hello-world-umfeld` reduces file size significantly )

---

## TODO

### Add toolchain CMake to SDK

```sh
cat > toolchain-rocknix-aarch64.cmake <<'EOF'
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

if(NOT DEFINED CMAKE_SYSROOT)
  message(FATAL_ERROR "CMAKE_SYSROOT is not set. configure with -DCMAKE_SYSROOT=/path/to/sysroot")
endif()

# make lld actually use the target sysroot when resolving -lxxx
set(_SYSROOT_LIBDIR "${CMAKE_SYSROOT}/usr/lib")

# for plain ELF link, lld needs an explicit --sysroot (GCC's --sysroot is not always enough)
string(APPEND CMAKE_EXE_LINKER_FLAGS_INIT " -Wl,--sysroot=${CMAKE_SYSROOT}")
string(APPEND CMAKE_SHARED_LINKER_FLAGS_INIT " -Wl,--sysroot=${CMAKE_SYSROOT}")
string(APPEND CMAKE_MODULE_LINKER_FLAGS_INIT " -Wl,--sysroot=${CMAKE_SYSROOT}")

# ensure target libs are on the search path for the final app link
string(APPEND CMAKE_EXE_LINKER_FLAGS_INIT " -L${_SYSROOT_LIBDIR} -Wl,-rpath-link,${_SYSROOT_LIBDIR}")

find_program(_LD_LLD NAMES ld.lld REQUIRED)
get_filename_component(_lld_bin "${_LD_LLD}" DIRECTORY)

if(NOT EXISTS "${_lld_bin}/ld.lld")
  message(FATAL_ERROR "found ld.lld but bin dir does not contain ld.lld: ${_lld_bin}")
endif()

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_C_COMPILER   aarch64-unknown-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-unknown-linux-gnu-g++)

# make GCC drive lld, but keep GCC's default startup / lib search
set(CMAKE_C_FLAGS_INIT   "-B\"${_lld_bin}\" -fuse-ld=lld")
set(CMAKE_CXX_FLAGS_INIT "-B\"${_lld_bin}\" -fuse-ld=lld")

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
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static-libgcc -static-libstdc++ -L\"${TOOLCHAIN_LIBDIR}\"")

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
```

### Fix `SYSROOT`

in the original sysroot there are symlink errors and absolute paths that cause the `SYSROOT` to brake when used elsewhere.

fix:

```sh
cd "$SYSROOT/usr/lib/pkgconfig"

# example pattern: if foo.pc points to /mnt/.../bar.pc and bar.pc exists here, copy it
for l in *.pc; do
  [ -L "$l" ] || continue
  target="$(readlink "$l")"
  base="$(basename "$target")"
  if [ -f "$base" ]; then
    rm -f "$l"
    cp -f "$base" "$l"
    echo "fixed $l from $base"
  fi
done

PCDIR="$SYSROOT/usr/lib/pkgconfig"

# list offenders
grep -RIl '/mnt/rocknix/' "$PCDIR" | head

# patch: rewrite any absolute /mnt/rocknix/.../sysroot/usr to /usr
# and .../sysroot to /
for f in $(grep -RIl '/mnt/rocknix/' "$PCDIR"); do
  sed -i '' \
    -e 's|/mnt/rocknix/distribution/build[^ ]*/toolchain/[^ ]*/sysroot/usr|/usr|g' \
    -e 's|/mnt/rocknix/distribution/build[^ ]*/toolchain/[^ ]*/sysroot|/|g' \
    "$f"
done

# broken lin symlinks

find -L "$SYSROOT/usr/lib" -maxdepth 1 -type l -print

cd "$SYSROOT/usr/lib" || exit 1

# fix symlinks like libfoo.so -> /mnt/rocknix/.../libfoo.so.X by relinking to local basename
for l in lib*.so lib*.so.*; do
  [ -L "$l" ] || continue

  tgt="$(readlink "$l")"

  # if it's absolute (or looks like your build path), try to relink to a local file with same basename
  case "$tgt" in
    /*|mnt/*)
      base="$(basename "$tgt")"
      if [ -e "$base" ]; then
        echo "fixing $l -> $base"
        ln -sf "$base" "$l"
      fi
      ;;
  esac
done
```

also run this in `SYSROOT` folder:

```sh
set -e

# helper: replace a symlink with a new symlink (relative target)
relink() {
  local link="$1"
  local target="$2"
  if [ -e "$SYSROOT/usr/include/$target" ]; then
    rm -f "$SYSROOT/usr/include/$link"
    ln -s "$target" "$SYSROOT/usr/include/$link"
    echo "ok: $link -> $target"
  else
    echo "skip: $link (missing $SYSROOT/usr/include/$target)"
  fi
}

# png
relink "png.h"        "libpng16/png.h"
relink "pngconf.h"    "libpng16/pngconf.h"
relink "pnglibconf.h" "libpng16/pnglibconf.h"

# com_err
relink "com_err.h" "et/com_err.h"

# espeak
mkdir -p "$SYSROOT/usr/include/espeak"
if [ -e "$SYSROOT/usr/include/espeak-ng/speak_lib.h" ]; then
  rm -f "$SYSROOT/usr/include/espeak/speak_lib.h"
  ln -s "../espeak-ng/speak_lib.h" "$SYSROOT/usr/include/espeak/speak_lib.h"
  echo "ok: espeak/speak_lib.h -> ../espeak-ng/speak_lib.h"
else
  echo "skip: espeak/speak_lib.h (missing espeak-ng/speak_lib.h)"
fi

# ncurses (try ncursesw first, then fallback to curses.h)
if [ -d "$SYSROOT/usr/include/ncursesw" ]; then
  rm -f "$SYSROOT/usr/include/ncurses"
  ln -s "ncursesw" "$SYSROOT/usr/include/ncurses"
  echo "ok: ncurses -> ncursesw"

  if [ -e "$SYSROOT/usr/include/ncursesw/ncurses.h" ]; then
    rm -f "$SYSROOT/usr/include/ncurses.h"
    ln -s "ncursesw/ncurses.h" "$SYSROOT/usr/include/ncurses.h"
    echo "ok: ncurses.h -> ncursesw/ncurses.h"
  fi
elif [ -e "$SYSROOT/usr/include/curses.h" ]; then
  rm -f "$SYSROOT/usr/include/ncurses.h"
  ln -s "curses.h" "$SYSROOT/usr/include/ncurses.h"
  echo "ok: ncurses.h -> curses.h"
else
  echo "skip: ncurses* (no ncursesw/ or curses.h found)"
fi

# remove the two bogus symlinks
rm -f "$SYSROOT/usr/include/ncurses" "$SYSROOT/usr/include/ncursesw"

# recreate directories
mkdir -p "$SYSROOT/usr/include/ncurses" "$SYSROOT/usr/include/ncursesw"

# populate them by copying from the *actual* include location inside the sysroot
# (usually the headers already live in $SYSROOT/usr/include/)
# try to copy ncursesw headers first
if [ -f "$SYSROOT/usr/include/ncursesw/curses.h" ]; then
  : # already there
else
  # look for ncursesw headers in the sysroot include root
  for f in curses.h ncurses.h ncurses_dll.h term.h termcap.h unctrl.h panel.h menu.h form.h eti.h; do
    [ -f "$SYSROOT/usr/include/$f" ] && cp -a "$SYSROOT/usr/include/$f" "$SYSROOT/usr/include/ncursesw/" || true
  done
fi

# some projects include <ncurses.h> via the ncurses/ dir
if [ -f "$SYSROOT/usr/include/ncursesw/ncurses.h" ]; then
  cp -a "$SYSROOT/usr/include/ncursesw/ncurses.h" "$SYSROOT/usr/include/ncurses/ncurses.h"
fi
if [ -f "$SYSROOT/usr/include/ncursesw/curses.h" ]; then
  cp -a "$SYSROOT/usr/include/ncursesw/curses.h" "$SYSROOT/usr/include/ncurses/curses.h"
fi
```

check if there are still absolute links:

```sh
while IFS= read -r l; do
  echo "$l -> $(readlink "$l")"
done < <(find -L "$SYSROOT/usr/include" -type l -print)
```