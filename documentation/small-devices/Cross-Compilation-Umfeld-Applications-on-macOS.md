# Umfeld / Small Devices / Cross Compilation Umfeld Applications on macOS

this article describes how to use a cross compilation setup ( with sysroot and toolchain ) to compile applications for *small devices*.

## Install Umfeld ROCKNIX SDK on Host

download the Umfeld ROCKNIX SDK from:

[http://dm-hb.de/umfeld-rocknix-sdk](http://dm-hb.de/umfeld-rocknix-sdk)

after unpacking, the SDK directory has this structure:

```
umfeld-rocknix-sdk
├── env.sh
├── README.md
├── setup.sh
├── sysroot
    └── ...
└── toolchain
    └── toolchain-rocknix-aarch64.cmake
```

## Setup Environment

source the `setup.sh` file in the SDK directory:

```sh
source /path/to/umfeld-rocknix-sdk/setup.sh
```

this sets the following variables in your shell:

- `UMFELD_SYSROOT` :: target sysroot
- `UMFELD_TOOLCHAIN_FILE` :: CMake toolchain file
- `PKG_CONFIG_*` :: configured to resolve target libraries only

and, if necessary installs `aarch64-unknown-linux-gnu` and `lld` with Homebrew.

note, the environment must be sourced once per shell session.

## Build an Umfeld Application

run the following commands inside your Umfeld application directory ( the folder containing `CMakeLists.txt` ):

```sh
cmake -B build \
  -DCMAKE_TOOLCHAIN_FILE="$UMFELD_TOOLCHAIN_FILE" \
  -DCMAKE_SYSROOT="$UMFELD_SYSROOT"
cmake --build build --parallel
```

this produces an AArch64 Linux binary linked against the ROCKNIX sysroot.

ensure your `CMakeLists.txt` contains:

```cmake
set(UMFELD_OPENGL_VERSION "OPENGL_ES_3_0")
```

## Deploy to Device

copy the resulting binary to the device via `scp` e.g:

```sh
export HANDHELD_IP=192.168.178.15 # device IP can be found in Settings > Network
scp ./build/umfeld-application root@$HANDHELD_IP:/roms/ports/ # application name may vary
```

for development, it is recommended to run the binary via SSH. for distribution, package it as a PortMaster port.

*small devices* must run a customized ROCKNIX ( e.g [Umfeld ROCKNIX H700](http://dm-hb.de/umfeld-rocknix-h700) or [Umfeld ROCKNIX RK3326](http://dm-hb.de/umfeld-rocknix-rk3326) ).

## Reducing Binary Size

after building, you can significantly reduce binary size by stripping unused symbols:

```sh
aarch64-unknown-linux-gnu-strip --strip-unneeded ./build/umfeld-application
```
