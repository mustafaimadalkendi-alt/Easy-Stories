# Umfeld / Small Devices / Cross Compiling Umfeld Applications with Docker Image

below is a minimal, practical Umfeld ROCKNIX SDK that can be used to cross-compile *Umfeld* applications in a docker image.

## Setup Docker Image

the following commands assume that the image is tagged with `ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700`.

load docker image from registry:

```sh
docker pull --platform linux/amd64 \
  ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700
```

or load docker image from file at [http://dm-hb.de/umfeld-rocknix-sdk](http://dm-hb.de/umfeld-rocknix-sdk):

```sh
gunzip -c umfeld-rocknix-sdk_2025.12-h700.tar.gz | docker load
```

### Configure and Build *Umfeld* example applications

to build examples from `umfeld-examples` navigate to the respective example folder ( i.e the folder containing `CMakeLists.txt` ).

the configure project with:

```sh
docker run --rm -it --platform linux/amd64 \
  -v "$(cd ../../.. && pwd):/workspace" \
  -w /workspace/umfeld-examples/Basics/minimal \
  ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700 \
  rocknix-cmake
```

and build project with:

```sh
docker run --rm -it --platform linux/amd64 \
  -v "$(cd ../../.. && pwd):/workspace" \
  -w /workspace/umfeld-examples/Basics/minimal \
  ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700 \
  rocknix-build
```

the *exectuable* will be produced into local `./build/` folder.

## Tips and Tricks

### OpenGL ES

most *small devices* require *OpenGL ES 3.0* i.e `CMakeLists.txt` needs to be modified like so:

```cmake
set(UMFELD_OPENGL_VERSION "OPENGL_ES_3_0")
```

### PortMaster

when working with PortMaster, the *exectuable* is what usually replaces the `portexecutable.aarch64` file in the PortMaster package. 

the *exectuable* can be replaced simply by copying it to the *small device*. e.g with `scp`:

```sh
scp ./build/minimal root@192.168.178.47:/storage/roms/ports/hello-app/portexecutable.aarch64
```

or `rsync`:

```sh
rsync -av --delete ./build/minimal root@192.168.178.47:/storage/roms/ports/hello-app/portexecutable.aarch64`
```

### Running Executable via SSH

alternatively, an *executable* can be copied and run from a remote SSH shell:

```sh
scp ./build/minimal root@192.168.178.47:/storage/roms/ports/
ssh root@192.168.178.47 # passowrd: rocknix
/storage/roms/ports/minimal 
```

this approach also has the advantage of being able to see all of the application’s console output, which in PortMaster packages is only possible by monitoring a log file.

note, that this approach does not work on all *small devices*. e.g on Raspberry Pi OS extra measures are required to run graphic applications via SSH ( see [Running KMSDRM Applications from Remote SSH session](https://codeberg.org/Umfeld/umfeld/src/branch/main/documentation/Umfeld-on-RPI.md#running-kmsdrm-applications-from-remote-ssh-session) and [X11 Forwarding](https://codeberg.org/Umfeld/umfeld/src/branch/main/documentation/Umfeld-on-RPI.md#x11-forwarding) ).

### Quick Test for Docker Image

in case something bails, the integrity of the SDK in the docker image can be tested by running the following command:

```sh
docker run --rm -it --platform linux/amd64 \
  ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700 \
  bash -lc 'uname -m ; aarch64-rocknix-linux-gnu-gcc --version ; cmake --version'
```

approximate expected output:

```sh
ROCKNIX SDK:
  ROCKNIX_TC=/opt/rocknix/toolchain
  SYSROOT=/opt/rocknix/toolchain/aarch64-rocknix-linux-gnu/sysroot
  CC=/opt/rocknix/toolchain/bin/aarch64-rocknix-linux-gnu-gcc
  PKG_CONFIG=/opt/rocknix/toolchain/bin/pkg-config
  pkg-config=/usr/bin/pkg-config
x86_64
aarch64-rocknix-linux-gnu-gcc-14.2.0 (GCC) 14.2.0
Copyright (C) 2024 Free Software Foundation, Inc.
This is free software; see the source for copying conditions.  There is NO
warranty; not even for MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

cmake version 3.22.1

CMake suite maintained and supported by Kitware (kitware.com/cmake).
```
