# Umfeld / Small Devices / Cross Compiling Umfeld Applications on macOS

this article describes how to use a *Software Development Kit* (SDK) to setup toolchain and sysroot in order to cross compile *Umfeld* applications for *small devices* on a host machine. in this article the host is a i.e macOS system. 

however, the process is VERY similar on most Linux distributions and would *only* require replacing the cross compiler toolkit in the toolchain.

## Install Umfeld RPI or ROCKNIX SDK on Host

download the SDK from:

- [Umfeld ROCKNIX SDK](http://dm-hb.de/umfeld-rocknix-sdk)
- [Umfeld RPI OS SDK](http://dm-hb.de/umfeld-rpios-sdk )

after unpacking, the SDK directory has this structure ( for Umfeld ROCKNIX SDK ):

```
/path/to/umfeld-rocknix-sdk
├── env.sh
├── README.md
├── setup.sh
├── sysroot
│   └── ...
└── toolchain
    └── toolchain-rocknix-aarch64.cmake
```

## Setup Environment

source the `setup.sh` file in the SDK directory:

```sh
source /path/to/umfeld-sdk/setup.sh
```

this sets the following variables in the current shell:

- `UMFELD_SYSROOT` :: target sysroot
- `UMFELD_TOOLCHAIN_FILE` :: CMake toolchain file
- `PKG_CONFIG_*` :: configured to resolve target libraries only

and, if necessary installs `aarch64-unknown-linux-gnu` and `lld` with Homebrew.

note, the environment must be sourced once per shell session.

## Build an Umfeld Application

run the following commands inside an *Umfeld* application directory ( i.e the folder containing `CMakeLists.txt` ):

```sh
cmake -B build \
  -DCMAKE_TOOLCHAIN_FILE="$UMFELD_TOOLCHAIN_FILE" \
  -DCMAKE_SYSROOT="$UMFELD_SYSROOT"
cmake --build build --parallel
```

this produces an *executable* AArch64 Linux binary linked against the sysroot.

## Tips and Tricks

### OpenGL ES

most *small devices* only work with or at least prefer *OpenGL ES*. in such a case make ensure your `CMakeLists.txt` sets the right OpenGL version:

```cmake
set(UMFELD_OPENGL_VERSION "OPENGL_ES_3_0")
```

### Deploy to Device

*small devices* must run a customized ROCKNIX or custom Raspberry Pi OS e.g:

- [Umfeld ROCKNIX H700](https://d3-is.de/umfeld-ROCKNIX-H700)
- [Umfeld ROCKNIX RK3326](https://d3-is.de/umfeld-ROCKNIX-RK3326)
- [Umfeld ROCKNIX RK3326 (a)](https://d3-is.de/umfeld-ROCKNIX-RK3326-a)
- [Umfeld ROCKNIX RK3326 (b)](https://d3-is.de/umfeld-ROCKNIX-RK3326-b)
- [Umfeld RPI OS](https://d3-is.de/umfeld-rpi)

#### Development

for development, it is recommended to copy the resulting *executable* to the *small device* via `scp` e.g:

```sh
export HANDHELD_IP=192.168.178.15 # device IP can be found in Settings > Network
scp ./build/umfeld-application root@$HANDHELD_IP:/roms/ports/ # location + executable name may vary
```

and run it locally via SSH e.g: 

```sh
export HANDHELD_IP=192.168.178.15 # device IP can be found in Settings > Network
ssh root@$HANDHELD_IP # login name may vary
/roms/ports/umfeld-application # location and executable name may vary
```

or run it from the host machine via SSH:

```sh
ssh -t root@$HANDHELD_IP '
export XDG_RUNTIME_DIR=/run/0-runtime-dir
export WAYLAND_DISPLAY=wayland-1
export SDL_VIDEODRIVER=wayland
export SDL_AUDIODRIVER=pulse
/roms/ports/umfeld-application 
'
```

the above commands assume that `HANDHELD_IP` is set to the small device’s IP address and that the application or executable is called `umfeld-application` and is located at `/roms/ports/umfeld-application `.

#### Distribution

for distribution, it is recommended to create a PortMaster port and launch the application via PortMaster.

### Reducing Binary Size

after building, you can significantly reduce binary size by stripping unused symbols:

```sh
aarch64-unknown-linux-gnu-strip --strip-unneeded ./build/umfeld-application
```
