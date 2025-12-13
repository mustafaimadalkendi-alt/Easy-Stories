# Umfeld / Handhelds / ROCKNIX Create SDK

==first show how to download and use it … and then show how to create it==


==----------------------------------------------------------------------==

Below is a minimal, practical ROCKNIX SDK Docker image that you can build on your Linux box (where the toolchain exists) and then distribute so macOS / Linux users can cross-compile umfeld apps in Docker.

It:

- bundles the ROCKNIX toolchain + sysroot
- sets up PATH + sysroot + pkg-config
- provides a tiny wrapper command rocknix-cmake / rocknix-build

---

# Folder Layout On Your Linux Box

Create a small “sdk-docker” folder somewhere:

```
mkdir -p ~/sdk-docker/rocknix-sdk
cd ~/sdk-docker/rocknix-sdk
```

Copy the toolchain directory into the build context (example H700 aarch64):

```
export ROCKNIX_PATH=/mnt/rocknix/distribution
cp -a "$ROCKNIX_PATH/build.ROCKNIX-H700.aarch64/toolchain" ./toolchain
```

(You can also use RK3326 aarch64 toolchain instead; the image can be device-specific or you can build one per device.)

---

# Dockerfile

Create Dockerfile:

```
FROM ubuntu:22.04

ARG DEBIAN_FRONTEND=noninteractive

# Basic build tooling
RUN apt-get update && apt-get install -y --no-install-recommends \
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
 && rm -rf /var/lib/apt/lists/*

# Install your ROCKNIX toolchain+sysroot into the image
# (copied from your build machine into the docker build context)
COPY toolchain /opt/rocknix/toolchain

# Convenience: keep this path stable
ENV ROCKNIX_TC=/opt/rocknix/toolchain
ENV SYSROOT=/opt/rocknix/toolchain/aarch64-rocknix-linux-gnu/sysroot

# Make sure we always use the toolchain’s pkg-config (important!)
ENV PATH=/opt/rocknix/toolchain/bin:$PATH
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

---

# CMake Toolchain File

Create rocknix-aarch64.toolchain.cmake:

```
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

---

# Entrypoint

Create entrypoint.sh:

```
#!/bin/bash
set -e

export ROCKNIX_TC="${ROCKNIX_TC:-/opt/rocknix/toolchain}"
export SYSROOT="${SYSROOT:-$ROCKNIX_TC/aarch64-rocknix-linux-gnu/sysroot}"

export PATH="$ROCKNIX_TC/bin:$PATH"
export PKG_CONFIG="${PKG_CONFIG:-$ROCKNIX_TC/bin/pkg-config}"

# Helpful debug if someone asks “what am I using?”
if [ "${ROCKNIX_SDK_BANNER:-1}" = "1" ]; then
  echo "ROCKNIX SDK:"
  echo "  ROCKNIX_TC=$ROCKNIX_TC"
  echo "  SYSROOT=$SYSROOT"
  echo "  CC=$(command -v aarch64-rocknix-linux-gnu-gcc || true)"
  echo "  PKG_CONFIG=$(command -v pkg-config || true)"
fi

exec "$@"
```

---

# Helper Commands

Create rocknix-cmake:

```
#!/bin/bash
set -e

cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE=/opt/rocknix/rocknix-aarch64.toolchain.cmake \
  -DCMAKE_BUILD_TYPE=Release \
  "$@"
```

Create rocknix-build:

```
#!/bin/bash
set -e
cmake --build build -j "$(nproc)"
```

---

# Build The Docker Image (On Linux)

From ~/sdk-docker/rocknix-sdk:

```
docker build -t umfeld/rocknix-sdk:2025.12 .
```

Optional: save it as a file to share without a registry:

```
docker save umfeld/rocknix-sdk:2025.12 | gzip > umfeld-rocknix-sdk_2025.12.tar.gz
```

Peers can load it with:

```
gunzip -c umfeld-rocknix-sdk_2025.12.tar.gz | docker load
```

---

# How Peers Use It (macOS/Linux)

From their app folder (contains CMakeLists.txt):

```
docker run --rm -it \
  -v "$PWD:/work" -w /work \
  umfeld/rocknix-sdk:2025.12 \
  rocknix-cmake

docker run --rm -it \
  -v "$PWD:/work" -w /work \
  umfeld/rocknix-sdk:2025.12 \
  rocknix-build
```

Output binary ends up in their local ./build/ folder (because it’s a bind mount).

---

# Notes For Your Future Self

- If you want one SDK per device, build two images:
    - umfeld/rocknix-sdk:h700-2025.12 (copy H700 toolchain)
        - umfeld/rocknix-sdk:rk3326-2025.12 (copy RK3326 toolchain)
    - If you want a single “generic aarch64” SDK, pick the toolchain/sysroot whose ABI + libs you want to standardize on (usually the one matching your “blessed” image).
- The CMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY env is a nice safety net for macOS Docker users.
  If you tell me whether you want one image per device or a single unified SDK, I’ll adjust the layout (tags, paths, docs) accordingly — and please, turn off the lights!

==----------------------------------------------------------------------==
