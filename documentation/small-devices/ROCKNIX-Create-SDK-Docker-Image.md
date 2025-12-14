# Umfeld / Handhelds / ROCKNIX Create SDK Docker Image

Below is a minimal, practical Umfeld ROCKNIX SDK that can be used to cross-compile *Umfeld* apps in Docker.

## Use Umfeld ROCKNIX SDK Docker Image

load docker image from registry:

```sh
docker pull --platform linux/amd64 \
  ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700
#docker pull ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700
```

or load docker image from [file](http://dm-hb.de/umfeld-rocknix-sdk):

```sh
gunzip -c umfeld-rocknix-sdk_2025.12-h700.tar.gz | docker load
```

quick smoke test ( move out of instruction ):

```sh
docker run --rm -it --platform linux/amd64 \
  ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700 \
  bash -lc 'uname -m ; aarch64-rocknix-linux-gnu-gcc --version ; cmake --version'
```

### build *Umfeld* application

from *Umfeld* app folder ( i.e containing `CMakeLists.txt` )

create CMake project:

```sh
docker run --rm -it --platform linux/amd64 \
  -v "$PWD:/work" -w /work \
  -v "$(cd ../../../umfeld && pwd):/deps/umfeld" \
  ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700 \
  rocknix-cmake
```

build project:

```sh
docker run --rm -it --platform linux/amd64 \
  -v "$PWD:/work" -w /work \
  -v "$(cd ../../../umfeld && pwd):/deps/umfeld" \
  ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700 \
  rocknix-build
```

binary ends up in local `./build/` folder.

## Create Umfeld ROCKNIX SDK Docker Image

- bundles the ROCKNIX toolchain + sysroot
- sets up PATH + sysroot + pkg-config
- provides a tiny wrapper command rocknix-cmake / rocknix-build

set environment variables:

```sh
export PROJECT=ROCKNIX
export DEVICE=H700 # or RK3326
export ARCH=aarch64
export ROCKNIX_VOLUME=/mnt/rocknix
export ROCKNIX_PATH=$ROCKNIX_VOLUME/distribution
export ROCKNIX_TC=$ROCKNIX_PATH/build.ROCKNIX-${DEVICE}.${ARCH}/toolchain
export UMFELD_ROCKNIX_SDK=$ROCKNIX_VOLUME/umfeld-rocknix-sdk
```

### 1. create a folder for the docker image:

```sh
mkdir -p $UMFELD_ROCKNIX_SDK
cd $UMFELD_ROCKNIX_SDK
```

### 2. copy the toolchain directory into the build context:

```sh
cp -a "$ROCKNIX_TC" ./toolchain
```

### 3. create `Dockerfile`:

```sh
nano Dockerfile
```

```Dockerfile
FROM ubuntu:22.04

ARG DEBIAN_FRONTEND=noninteractive

# Basic build tooling
RUN apt-get update && apt-get install -y --no-install-recommends \
    ccache \
    ca-certificates \
    bash \
    make \
    ninja-build \
    cmake \
    pkg-config \
    git \
    python3 \
    python3-pip \
    file \
    rsync \
    xz-utils \
    zip \
    binutils \
 && rm -rf /var/lib/apt/lists/*

# Install your ROCKNIX toolchain+sysroot into the image
# (copied from your build machine into the docker build context)
COPY toolchain /opt/rocknix/toolchain
# Provide legacy absolute path expected by ROCKNIX toolchain wrappers
RUN mkdir -p /mnt/rocknix/distribution/build.ROCKNIX-H700.aarch64 && \
    ln -sf /opt/rocknix/toolchain /mnt/rocknix/distribution/build.ROCKNIX-H700.aarch64/toolchain
# Provide the hardcoded ccache binary path used by compiler wrappers
RUN mkdir -p /mnt/rocknix/distribution/build.ROCKNIX-H700.aarch64/toolchain/bin && \
    ln -sf /usr/bin/ccache /mnt/rocknix/distribution/build.ROCKNIX-H700.aarch64/toolchain/bin/ccache
# Fix absolute paths inside pkg-config .pc files (sysroot relocation)
RUN set -e; \
    OLD="/mnt/rocknix/distribution/build.ROCKNIX-H700.aarch64/toolchain/aarch64-rocknix-linux-gnu/sysroot"; \
    NEW="/opt/rocknix/toolchain/aarch64-rocknix-linux-gnu/sysroot"; \
    find "$NEW" -type f -name '*.pc' -print0 \
      | xargs -0 sed -i "s|$OLD|$NEW|g"

# Convenience: keep this path stable
ENV ROCKNIX_TC=/opt/rocknix/toolchain
ENV SYSROOT=/opt/rocknix/toolchain/aarch64-rocknix-linux-gnu/sysroot

# Make sure we always use the toolchain’s pkg-config (important!)
ENV PATH=$PATH:/opt/rocknix/toolchain/bin
ENV PKG_CONFIG=/opt/rocknix/toolchain/bin/pkg-config

# Many cross toolchains expect these; harmless if redundant
ENV PKG_CONFIG_SYSROOT_DIR=/opt/rocknix/toolchain/aarch64-rocknix-linux-gnu/sysroot
ENV PKG_CONFIG_LIBDIR=/opt/rocknix/toolchain/aarch64-rocknix-linux-gnu/sysroot/usr/lib/pkgconfig:/opt/rocknix/toolchain/aarch64-rocknix-linux-gnu/sysroot/usr/share/pkgconfig
ENV PKG_CONFIG_PATH=

# CMake cross behaviour: avoid try-run on host in some projects
ENV CMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY

# Drop in a canonical toolchain file + helper scripts
COPY rocknix-aarch64.toolchain.cmake /opt/rocknix/rocknix-aarch64.toolchain.cmake
COPY entrypoint.sh /usr/local/bin/rocknix-entry
COPY rocknix-cmake /usr/local/bin/rocknix-cmake
COPY rocknix-build /usr/local/bin/rocknix-build

RUN chmod +x /usr/local/bin/rocknix-entry /usr/local/bin/rocknix-cmake /usr/local/bin/rocknix-build

WORKDIR /work
ENTRYPOINT ["/usr/local/bin/rocknix-entry"]
CMD ["bash"]
```

### 4. create CMake toolchain file

```sh
nano rocknix-aarch64.toolchain.cmake
```

```cmake
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(ROCKNIX_TC "/opt/rocknix/toolchain")
set(CMAKE_SYSROOT "${ROCKNIX_TC}/aarch64-rocknix-linux-gnu/sysroot")

set(CMAKE_C_COMPILER   "${ROCKNIX_TC}/bin/aarch64-rocknix-linux-gnu-gcc")
set(CMAKE_CXX_COMPILER "${ROCKNIX_TC}/bin/aarch64-rocknix-linux-gnu-g++")

set(CMAKE_FIND_ROOT_PATH "${CMAKE_SYSROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Ensure CMake uses the toolchain's pkg-config
set(PKG_CONFIG_EXECUTABLE "${ROCKNIX_TC}/bin/pkg-config")

# Ensure pkg-config is sysroot-aware (matches container ENV)
set(ENV{PKG_CONFIG_SYSROOT_DIR} "${CMAKE_SYSROOT}")
set(ENV{PKG_CONFIG_LIBDIR}
    "${CMAKE_SYSROOT}/usr/lib/pkgconfig:${CMAKE_SYSROOT}/usr/share/pkgconfig")
set(ENV{PKG_CONFIG_PATH} "")
```

### 5. create entry point

```sh
nano entrypoint.sh
```

```sh
#!/bin/bash
set -e

# disable ccache; toolchain wrappers are not relocatable otherwise
export CCACHE_DISABLE=1
unset CCACHE
unset CMAKE_C_COMPILER_LAUNCHER
unset CMAKE_CXX_COMPILER_LAUNCHER

export ROCKNIX_TC="${ROCKNIX_TC:-/opt/rocknix/toolchain}"
export SYSROOT="${SYSROOT:-$ROCKNIX_TC/aarch64-rocknix-linux-gnu/sysroot}"

export PATH="$PATH:$ROCKNIX_TC/bin"
#export PKG_CONFIG="${PKG_CONFIG:-$ROCKNIX_TC/bin/pkg-config}"
export PKG_CONFIG="$ROCKNIX_TC/bin/pkg-config"

# Helpful debug if someone asks “what am I using?”
if [ "${ROCKNIX_SDK_BANNER:-1}" = "1" ]; then
  echo "ROCKNIX SDK:"
  echo "  ROCKNIX_TC=$ROCKNIX_TC"
  echo "  SYSROOT=$SYSROOT"
  echo "  CC=$(command -v aarch64-rocknix-linux-gnu-gcc || true)"
  echo "  PKG_CONFIG=$PKG_CONFIG"
  echo "  pkg-config=$(command -v pkg-config || true)"
fi

exec "$@"
```

### 6. create helper commands script

```sh
nano rocknix-cmake
```

```sh
#!/bin/bash
set -e

cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE=/opt/rocknix/rocknix-aarch64.toolchain.cmake \
  -DCMAKE_BUILD_TYPE=Release \
  "$@"
```

```sh
nano rocknix-build
```

```sh
#!/bin/bash
set -e
cmake --build build -j "$(nproc)"
```

### 7. build docker image

```sh
docker build -t umfeld/rocknix-sdk:2025.12 .
```

local smoke test:

```sh
docker run --rm -it umfeld/rocknix-sdk:2025.12 \
  bash -lc 'which cmake; cmake --version'
# -> /usr/bin/cmake
docker run --rm -it umfeld/rocknix-sdk:2025.12 \
  bash -lc 'aarch64-rocknix-linux-gnu-gcc --version'
# this should not error with /mnt/rocknix/.../ccache: not found.
docker run --rm -it umfeld/rocknix-sdk:2025.12 \
  bash -lc 'cat > /tmp/t.c <<EOF
int main(){return 0;}
EOF
aarch64-rocknix-linux-gnu-gcc /tmp/t.c -c -o /tmp/t.o
file /tmp/t.o'
```

push to registry:

```sh
docker tag umfeld/rocknix-sdk:2025.12 ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700 # or '...:latest-h700'
docker push ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700
```

and save image to file:

```sh
#docker save umfeld/rocknix-sdk:2025.12 | gzip >  umfeld-rocknix-sdk_2025.12-h700.tar.gz
docker save ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700 | gzip > umfeld-rocknix-sdk_2025.12-h700.tar.gz
```
