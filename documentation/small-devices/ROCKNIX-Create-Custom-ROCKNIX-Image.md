# Umfeld / Small Devices / Create Custom ROCKNIX Image

this article describes the process of setting up a ROCKNIX development environment on a host machine. the host system is an Ubuntu Desktop Linux ( v22.04 ) as suggested by the ROCKNIX developers.

1. build ROCKNIX distribution
2. add packages to ROCKNIX
    1. add SDL3
    2. add GLM
3. update modified distribution
4. create ROCKNIX image
5. install ROCKNIX image
6. extract ROCKNIX sysroot 

## build ROCKNIX distribution

the goal is to build a clean, distributable ROCKNIX image with docker for RK3326 ( R36S ) and H700 ( Anbernic RG40XXV ). first on Ubuntu 22.04 ( as proposed by ROCKNIX documentation ) and later maybe export to macOS ( full build does not work see below ).

following instructions [Building ROCKNIX locally](https://rocknix.org/contribute/build/) ( with docker already installed ):

```sh
export ROCKNIX_PATH=/mnt/rocknix/distribution # used later
cd /mnt/rocknix/
git clone https://github.com/dennisppaul/distribution.git 
# forked from 'git clone https://github.com/ROCKNIX/distribution.git'
cd distribution
make docker-image-build 
make docker-H700 # or make docker-RK3326
```

<!--
> [!NOTE] Building with Docker on macOS is Broken
> @date(2025-12-04) building a clean image did not work on macOS ( on apple silicon ) with docker. build fails with *weird* docker issues likely related to the emulation layer. these commands were used:
> 
> ```sh
> cd $HOME/Documents/dev/rocknix
> git clone https://github.com/ROCKNIX/distribution.git
> cd distribution
> make docker-image-build
> export TMPDIR=/tmp # fixes tmp dir issue on macOS
> make docker-H700 # or make docker-RK3326
> ```
-->

## add packages to ROCKNIX

after a distribution build ran through cleanly packages can be added. according to the documentation the procedure to add a package is as follows:

- add source folder
- add package folder
- add package to virtual package tree

### add SDL3

#### 1. set ROCKNIX distribution path and SDL3 version

```sh
export ROCKNIX_PATH=/mnt/rocknix/distribution
export SDL_PKG_VERSION="3.4.2" # also needed for sources and in `package.mk`
```

#### 2. add sources

```sh
mkdir -p $ROCKNIX_PATH/sources/SDL3
cd $ROCKNIX_PATH/sources/SDL3
wget https://www.libsdl.org/release/SDL3-$SDL_PKG_VERSION.tar.gz
export SHA_256_SUM=$(sha256sum SDL3-$SDL_PKG_VERSION.tar.gz | awk '{print $1}') # also needed in `package.mk`
echo $SHA_256_SUM > SDL3-$SDL_PKG_VERSION.tar.gz.sha256
```
    
#### 3. create package folder

```sh
mkdir -p $ROCKNIX_PATH/projects/ROCKNIX/packages/graphics/SDL3
```

#### 4. add `package.mk` to package folder with configuration

<!--
@TODO(⚠️ check if `-DSDL_X11_XTEST=OFF` is fine)

```sh
cat <<EOF > $ROCKNIX_PATH/projects/ROCKNIX/packages/graphics/SDL3/package.mk
# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2018-present Team LibreELEC (https://libreelec.tv)

PKG_NAME="SDL3"
PKG_VERSION="$SDL_PKG_VERSION"
PKG_SHA256="$SHA_256_SUM"
PKG_LICENSE="zlib"
PKG_SITE="https://www.libsdl.org/"
PKG_URL="https://www.libsdl.org/release/SDL3-$SDL_PKG_VERSION.tar.gz"
#PKG_DEPENDS_TARGET="toolchain alsa-lib systemd dbus pulseaudio libdrm SDL3:host"
PKG_DEPENDS_TARGET="toolchain alsa-lib systemd dbus pulseaudio libdrm"
PKG_LONGDESC="Simple DirectMedia Layer is a cross-platform development library designed to provide low level access to audio, keyboard, mouse, joystick, and graphics hardware via OpenGL and Direct3D."
PKG_SHORTDESC="Simple DirectMedia Layer is a cross-platform development library"
#PKG_DEPENDS_HOST="toolchain:host distutilscross:host"
PKG_TOOLCHAIN="cmake"
PKG_CMAKE_OPTS_TARGET=" \
  -DSDL_SHARED=ON \
  -DSDL_STATIC=OFF \
  -DSDL_TESTS=OFF \
  -DSDL_INSTALL_TESTS=OFF \
  -DSDL_X11_XSCRNSAVER=OFF \
  -DSDL_X11_XTEST=OFF \
"
EOF
```
alternative *smarter* version: ==@TODO(needs testing)==
-->

```sh
cat <<'EOF' > "$ROCKNIX_PATH/projects/ROCKNIX/packages/graphics/SDL3/package.mk"
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2024 ROCKNIX

PKG_NAME="SDL3"
PKG_VERSION="$SDL_PKG_VERSION"
PKG_SHA256="$SHA_256_SUM"
PKG_LICENSE="zlib"
PKG_SITE="https://www.libsdl.org/"
PKG_URL="https://www.libsdl.org/release/SDL3-${PKG_VERSION}.tar.gz"
PKG_DEPENDS_TARGET="toolchain alsa-lib systemd dbus pulseaudio libdrm"
PKG_LONGDESC="Simple DirectMedia Layer 3 - cross-platform low-level access to audio, keyboard, mouse, joystick, and graphics hardware."
PKG_TOOLCHAIN="cmake"

if [ ! "${OPENGL_SUPPORT}" = "no" ]; then
  PKG_DEPENDS_TARGET+=" ${OPENGL} glu"
  PKG_CMAKE_OPTS_TARGET+=" -DSDL_OPENGL=ON \
                           -DSDL_KMSDRM=OFF \
                           -DSDL_KMSDRM_SHARED=OFF"
else
  PKG_CMAKE_OPTS_TARGET+=" -DSDL_OPENGL=OFF \
                           -DSDL_KMSDRM=OFF \
                           -DSDL_KMSDRM_SHARED=OFF"
fi

if [ "${OPENGLES_SUPPORT}" = "yes" ]; then
  PKG_DEPENDS_TARGET+=" ${OPENGLES}"
  PKG_CMAKE_OPTS_TARGET+=" -DSDL_OPENGLES=ON \
                           -DSDL_KMSDRM=ON \
                           -DSDL_KMSDRM_SHARED=ON"
else
  PKG_CMAKE_OPTS_TARGET+=" -DSDL_OPENGLES=OFF"
fi

if [ "${VULKAN_SUPPORT}" = "yes" ]; then
  PKG_DEPENDS_TARGET+=" ${VULKAN}"
  PKG_CMAKE_OPTS_TARGET+=" -DSDL_VULKAN=ON \
                           -DSDL_RENDER_VULKAN=ON"
else
  PKG_CMAKE_OPTS_TARGET+=" -DSDL_VULKAN=OFF \
                           -DSDL_RENDER_VULKAN=OFF"
fi

if [ "${DISPLAYSERVER}" = "wl" ]; then
  PKG_DEPENDS_TARGET+=" wayland"
  case ${ARCH} in
    arm)
      true
      ;;
    *)
      PKG_DEPENDS_TARGET+=" ${WINDOWMANAGER}"
      ;;
  esac
  PKG_CMAKE_OPTS_TARGET+=" -DSDL_WAYLAND=ON \
                           -DSDL_WAYLAND_SHARED=ON \
                           -DSDL_WAYLAND_LIBDECOR=OFF \
                           -DSDL_WAYLAND_LIBDECOR_SHARED=OFF"
else
  PKG_CMAKE_OPTS_TARGET+=" -DSDL_WAYLAND=OFF \
                           -DSDL_WAYLAND_SHARED=OFF \
                           -DSDL_WAYLAND_LIBDECOR=OFF \
                           -DSDL_WAYLAND_LIBDECOR_SHARED=OFF"
fi

case ${DEVICE} in
  RK*)
    PKG_DEPENDS_TARGET+=" librga"
    PKG_PATCH_DIRS_TARGET+="${DEVICE}"
    PKG_CMAKE_OPTS_TARGET+=" -DSDL_ROCKCHIP=ON"
  ;;
esac

pre_configure_target() {
  if [ -n "${PKG_PATCH_DIRS_TARGET}" ]; then
    if [ -d "${PKG_DIR}/patches/${PKG_PATCH_DIRS_TARGET}" ]; then
      cd $(get_build_dir SDL3)
      for PATCH in ${PKG_DIR}/patches/${PKG_PATCH_DIRS_TARGET}/*; do
        patch -p1 <${PATCH}
      done
      cd -
    fi
  fi

  export LDFLAGS="${LDFLAGS} -ludev"

  PKG_CMAKE_OPTS_TARGET+=" \
    -DSDL_SHARED=ON \
    -DSDL_STATIC=OFF \
    -DSDL_TESTS=OFF \
    -DSDL_INSTALL_TESTS=OFF \
    -DSDL_EXAMPLES=OFF \
    -DSDL_LIBC=ON \
    -DSDL_GCC_ATOMICS=ON \
    -DSDL_LIBUDEV=ON \
    -DSDL_DBUS=OFF \
    -DSDL_PTHREADS=ON \
    -DSDL_PTHREADS_SEM=ON \
    -DSDL_DLOPEN=ON \
    -DSDL_RPATH=OFF \
    -DSDL_CLOCK_GETTIME=OFF \
    -DSDL_OSS=OFF \
    -DSDL_ALSA=ON \
    -DSDL_ALSA_SHARED=ON \
    -DSDL_JACK=OFF \
    -DSDL_JACK_SHARED=OFF \
    -DSDL_PULSEAUDIO=ON \
    -DSDL_PULSEAUDIO_SHARED=ON \
    -DSDL_PIPEWIRE=ON \
    -DSDL_PIPEWIRE_SHARED=ON \
    -DSDL_SNDIO=OFF \
    -DSDL_SNDIO_SHARED=OFF \
    -DSDL_DISKAUDIO=OFF \
    -DSDL_DUMMYAUDIO=OFF \
    -DSDL_DUMMYVIDEO=OFF \
    -DSDL_DUMMYCAMERA=OFF \
    -DSDL_OFFSCREEN=OFF \
    -DSDL_COCOA=OFF \
    -DSDL_METAL=OFF \
    -DSDL_RENDER_METAL=OFF \
    -DSDL_RENDER_GPU=ON \
    -DSDL_RENDER_D3D=OFF \
    -DSDL_RENDER_D3D11=OFF \
    -DSDL_RENDER_D3D12=OFF \
    -DSDL_DIRECTX=OFF \
    -DSDL_VIVANTE=OFF \
    -DSDL_OPENVR=OFF \
    -DSDL_TSLIB=ON \
    -DSDL_HIDAPI=ON \
    -DSDL_HIDAPI_JOYSTICK=ON \
    -DSDL_HIDAPI_LIBUSB=OFF \
    -DSDL_HIDAPI_LIBUSB_SHARED=OFF \
    -DSDL_VIRTUAL_JOYSTICK=ON \
    -DSDL_FRIBIDI=OFF \
    -DSDL_FRIBIDI_SHARED=OFF \
    -DSDL_LIBTHAI=OFF \
    -DSDL_LIBTHAI_SHARED=OFF \
    -DSDL_LIBSAMPLERATE=OFF \
    -DSDL_ALTIVEC=OFF \
    -DSDL_X11=OFF \
    -DSDL_X11_SHARED=OFF \
    -DSDL_X11_XCURSOR=OFF \
    -DSDL_X11_XDBE=OFF \
    -DSDL_X11_XFIXES=OFF \
    -DSDL_X11_XINPUT=OFF \
    -DSDL_X11_XRANDR=OFF \
    -DSDL_X11_XSCRNSAVER=OFF \
    -DSDL_X11_XSHAPE=OFF \
    -DSDL_X11_XSYNC=OFF \
    -DSDL_X11_XTEST=OFF \
    -DSDL_XINPUT=OFF \
    -DSDL_IBUS=OFF \
    -DSDL_RPI=OFF \
    -DSDL_WASAPI=OFF \
    "
}

post_makeinstall_target() {
  # SDL3 uses CMake find_package only, no shell config script to patch
  rm -rf ${INSTALL}/usr/bin
}
EOF

[[ "$OSTYPE" == "darwin"* ]] && SED_INPLACE="-i ''" || SED_INPLACE="-i"
sed "${SED_INPLACE[@]}" "s/\$SDL_PKG_VERSION/$SDL_PKG_VERSION/g; s/\$SHA_256_SUM/$SHA_256_SUM/g" "$ROCKNIX_PATH/projects/ROCKNIX/packages/graphics/SDL3/package.mk"
```

#### 5. add package to virtual package tree

append `SDL3` to PKG_DEPENDS_TARGET in the virtual packages:

```sh
nano $ROCKNIX_PATH/projects/ROCKNIX/packages/virtual/arm/package.mk
nano $ROCKNIX_PATH/projects/ROCKNIX/packages/virtual/image/package.mk
```

#### 6. build package

```sh
cd $ROCKNIX_PATH
make docker-shell

export PROJECT=ROCKNIX
export DEVICE=H700 # or RK3326
export ARCH=aarch64 

./scripts/build SDL3
./scripts/install SDL3

# alternative one-line short form:
# PROJECT=ROCKNIX DEVICE=H700 ARCH=aarch64 ./scripts/build SDL3
# PROJECT=ROCKNIX DEVICE=H700 ARCH=aarch64 ./scripts/install SDL3
```

<!--
### add PortAudio

⚠️⚠️⚠️ NOTE `portaudio` 19.7.0 was not added as 19.6.0 was already installed. maybe remove this section from the documentation ⚠️⚠️⚠️

#### 1. Set paths + version

```sh
export ROCKNIX_PATH=/mnt/rocknix/distribution
export PORTAUDIO_PKG_VERSION="19.7.0"
```

#### 2. Add sources

```sh
mkdir -p $ROCKNIX_PATH/sources/portaudio
cd $ROCKNIX_PATH/sources/portaudio

wget https://github.com/PortAudio/portaudio/archive/refs/tags/v$PORTAUDIO_PKG_VERSION.tar.gz \
     -O portaudio-$PORTAUDIO_PKG_VERSION.tar.gz

export PORTAUDIO_SHA_256_SUM=$(sha256sum portaudio-$PORTAUDIO_PKG_VERSION.tar.gz | awk '{print $1}')
echo $PORTAUDIO_SHA_256_SUM > portaudio-$PORTAUDIO_PKG_VERSION.tar.gz.sha256
```

#### 3. Create package folder

```sh
mkdir -p $ROCKNIX_PATH/projects/ROCKNIX/packages/audio/portaudio
```

#### 4. Add `package.mk`

```sh
cat <<EOF > $ROCKNIX_PATH/projects/ROCKNIX/packages/audio/portaudio/package.mk
# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2018-present Team LibreELEC (https://libreelec.tv)

PKG_NAME="portaudio"
PKG_VERSION="$PORTAUDIO_PKG_VERSION"
PKG_SHA256="$PORTAUDIO_SHA_256_SUM"
PKG_LICENSE="MIT"
PKG_SITE="http://www.portaudio.com"
PKG_URL="https://github.com/PortAudio/portaudio/archive/refs/tags/v$PORTAUDIO_PKG_VERSION.tar.gz"
PKG_DEPENDS_TARGET="toolchain alsa-lib pulseaudio"
PKG_SECTION="audio"
PKG_SHORTDESC="Cross-platform audio I/O library"
PKG_LONGDESC="PortAudio is a cross-platform, open-source audio I/O library."

PKG_TOOLCHAIN="autotools"

PKG_CONFIGURE_OPTS_TARGET="--enable-shared \
                           --disable-static \
                           --with-alsa \
                           --without-jack \
                           --without-oss \
                           --without-sndio"
EOF
```

#### 5. Add to virtual packages

Add `portaudio` to the relevant virtual packages (like you did for SDL3):

```sh
nano $ROCKNIX_PATH/projects/ROCKNIX/packages/virtual/arm/package.mk
nano $ROCKNIX_PATH/projects/ROCKNIX/packages/virtual/image/package.mk
```

Append portaudio to the space-separated PKG_DEPENDS_TARGET lists where it makes sense (or only to the image where you need Umfeld).

#### 6. build package

```sh
cd $ROCKNIX_PATH
make docker-shell

export PROJECT=ROCKNIX
export DEVICE=H700 # or RK3326
export ARCH=aarch64

./scripts/build portaudio
./scripts/install portaudio
```

### add RtMidi

#### 1. Set version

```sh
export ROCKNIX_PATH=/mnt/rocknix/distribution
export RTMIDI_PKG_VERSION="6.0.0"
```

#### 2. Add sources

```sh
mkdir -p $ROCKNIX_PATH/sources/rtmidi
cd $ROCKNIX_PATH/sources/rtmidi

wget https://github.com/thestk/rtmidi/archive/refs/tags/$RTMIDI_PKG_VERSION.tar.gz \
     -O rtmidi-$RTMIDI_PKG_VERSION.tar.gz

export RTMIDI_SHA_256_SUM=$(sha256sum rtmidi-$RTMIDI_PKG_VERSION.tar.gz | awk '{print $1}')
echo $RTMIDI_SHA_256_SUM > rtmidi-$RTMIDI_PKG_VERSION.tar.gz.sha256
```

#### 3. Create package folder

```
mkdir -p $ROCKNIX_PATH/projects/ROCKNIX/packages/audio/rtmidi
```

#### 4. Add `package.mk`

```sh
cat <<EOF > $ROCKNIX_PATH/projects/ROCKNIX/packages/audio/rtmidi/package.mk
# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2018-present Team LibreELEC (https://libreelec.tv)

PKG_NAME="rtmidi"
PKG_VERSION="$RTMIDI_PKG_VERSION"
PKG_SHA256="$RTMIDI_SHA_256_SUM"
PKG_LICENSE="MIT"
PKG_SITE="https://www.music.mcgill.ca/~gary/rtmidi/"
PKG_URL="https://github.com/thestk/rtmidi/archive/refs/tags/$RTMIDI_PKG_VERSION.tar.gz"
PKG_DEPENDS_TARGET="toolchain alsa-lib"
PKG_SECTION="audio"
PKG_SHORTDESC="Realtime MIDI I/O C++ library"
PKG_LONGDESC="RtMidi provides a common API for realtime MIDI input/output across multiple platforms."

PKG_TOOLCHAIN="cmake"
PKG_CMAKE_OPTS_TARGET="-DRTMIDI_BUILD_SHARED_LIBS=ON \
                       -DRTMIDI_API_ALSA=ON \
                       -DRTMIDI_API_JACK=OFF \
                       -DRTMIDI_API_CORE=OFF \
                       -DRTMIDI_API_WINMM=OFF"
EOF
```

( if CMake options differ slightly, the build will complain but can be tweaked, this is, however, the usual pattern. )

#### 5. add package to virtual package tree

append `rtmidi` to PKG_DEPENDS_TARGET in the virtual packages:

```sh
nano $ROCKNIX_PATH/projects/ROCKNIX/packages/virtual/arm/package.mk
nano $ROCKNIX_PATH/projects/ROCKNIX/packages/virtual/image/package.mk
```

#### 6. build package

```sh
cd $ROCKNIX_PATH
make docker-shell

export PROJECT=ROCKNIX
export DEVICE=H700 # or RK3326
export ARCH=aarch64

./scripts/build rtmidi
./scripts/install rtmidi
```
-->

### add GLM

append `glm` to PKG_DEPENDS_TARGET in the virtual packages:

```sh
nano $ROCKNIX_PATH/projects/ROCKNIX/packages/virtual/arm/package.mk
nano $ROCKNIX_PATH/projects/ROCKNIX/packages/virtual/image/package.mk
```

## update modified distribution

```sh
cd $ROCKNIX_PATH
make docker-H700 # or make docker-RK3326
```

## create ROCKNIX image

note, that `make docker-$DEVICE` already creates a new ROCKNIX image.

```sh
cd $ROCKNIX_PATH
make docker-shell

export PROJECT=ROCKNIX
export DEVICE=H700 # or export DEVICE=RK3326
export ARCH=aarch64

./scripts/image mkimage
```

images are created in the `$ROCKNIX_PATH/target` folder e.g `$ROCKNIX_PATH/target/ROCKNIX-H700.aarch64-20251212.img.gz`

## install ROCKNIX image

⚠️⚠️⚠️ IMPORTANT ⚠️⚠️⚠️ after flashing the image ( with Raspberry Pi Imager or similar ) onto SD card but BEFORE booting for the first time. the images need to be modified!

### R36S

see [Game Console R35S/R36S / New displays (R36s of year 2024)](https://rocknix.org/devices/unbranded/game-console-r35s-r36s/#new-displays-r36s-of-year-2024):

- Determine which panel do you have (or just try every option until it works)
- Download a `mipi-panel.dtbo.r36s-panel*` [there](https://github.com/stolen/r.nix-distribution/releases/tag/panel_overlays)
- Rename the downloaded file and put it to a boot (`ROCKNIX`) partition as `overlays/mipi-panel.dtbo`

### RG40XXV

see [Anbernic H700 installation guide](https://rocknix.org/configure/h700-installation/)

DTB files are located in the folder device_trees of the ROCKNIX partition. locate your DTB and copy it in the root of of the ROCKNIX partition e.g on *macOS*:

```sh
export IMAGE_PATH=/Volumes/ROCKNIX/
cp $IMAGE_PATH/device_trees/sun50i-h700-anbernic-rg40xx-v.dtb $IMAGE_PATH/dtb.img
```

<!--

⚠️⚠️⚠️ REPLACED BY [ROCKNIX-Sysroot-Extraction](ROCKNIX-Sysroot-Extraction.md) ⚠️⚠️⚠️

## extract ROCKNIX sysroot 

```sh
export ROCKNIX_PATH=/mnt/rocknix/distribution
export ROCKNIX_IMAGES=/mnt/rocknix/images

export PROJECT=ROCKNIX
export DEVICE=H700 # or RK3326
export ARCH=aarch64
export ROCKNIX_SYSROOT=$ROCKNIX_PATH/build.$PROJECT-$DEVICE.$ARCH/toolchain/aarch64-rocknix-linux-gnu/sysroot 
# @note( sysroot is NOT at `$ROCKNIX_PATH/build.$PROJECT-$DEVICE.$ARCH/image/system` )

# TODO clean up names below
export ROCKNIX_SYSROOT_NAME=$PROJECT-$DEVICE.$ARCH-20260208-sysroot
export ROCKNIX_SYSROOT_DST=$ROCKNIX_IMAGES/$ROCKNIX_SYSROOT_NAME
export ROCKNIX_SYSROOT_TAR=$ROCKNIX_IMAGES/$ROCKNIX_SYSROOT_NAME.tar.gz

# operate on a temporary clone of the build sysroot

export TMP_SYSROOT=/mnt/rocknix/tmp-sdk-sysroot
rm -rf "$TMP_SYSROOT"
cp -a "$ROCKNIX_SYSROOT" "$TMP_SYSROOT"
cd "$TMP_SYSROOT"

find . -type l | while read -r link; do
  case "$link" in
    ./usr/share/man/*)
      # never touch man pages
      continue
      ;;
  esac

  target=$(readlink "$link")

  case "$target" in
    "$ROCKNIX_SYSROOT"/*)
      internal_path="${target#$ROCKNIX_SYSROOT/}"

      if [ -e "$internal_path" ]; then
        rel_target=$(realpath --relative-to="$(dirname "$link")" "$internal_path")
        rm "$link"
        ln -s "$rel_target" "$link"
      fi
      ;;
  esac
done

# remove man pages, caches, and logs

rm -rf usr/share/man
rm -rf var/cache var/log

# materialize header symlinks

find usr/include -type l | while read -r link; do
  target=$(readlink "$link")

  case "$target" in
    */build/*)
      if [ -f "$target" ]; then
        echo "Materializing header: $link"
        rm "$link"
        cp "$target" "$link"
      fi
      ;;
  esac
done

# check all symlinks are relative now

find . -type l -exec sh -c '
  t=$(readlink "$1")
  case "$t" in
    /*) echo "STILL ABSOLUTE: $1 -> $t" ;;
  esac
' sh {} \;

# fix package config

find usr/lib/pkgconfig -name '*.pc' | while read -r pc; do
  sed -i \
    -e "s|$ROCKNIX_SYSROOT||g" \
    "$pc"
done

rsync -a \
  --delete \
  --exclude='/usr/share/man/' \
  "$TMP_SYSROOT/" \
  "$ROCKNIX_SYSROOT_DST/"

# packed copy 

cd "$ROCKNIX_SYSROOT_DST"
tar \
  --numeric-owner \
  --xattrs \
  --acls \
  --selinux \
  --exclude=./var/cache \
  --exclude=./var/log \
  -czf \
  "$ROCKNIX_SYSROOT_TAR" \
  .
```

```sh
# REMOVE
scp "$ROCKNIX_SYSROOT_TAR" dennisppaul@192.168.178.50:/Users/dennisppaul/Documents/dev/umfeld/tmp/
```
-->

## appendix: copy images from host computer

copy all images after build ( run from host computer, not build machine ):

```sh
export BUILD_MACHINE_LOCATION=build-machine-login
export ROCKNIX_PATH=/mnt/rocknix/distribution
export UMFELD_IMAGE_PATH=$UMFELD_PATH/../../images/
export UMFELD_IMAGE_DATE=$(date +%Y%m%d)

rsync -a --progress $BUILD_MACHINE_LOCATION:$ROCKNIX_PATH/target/{\
ROCKNIX-H700.aarch64-$UMFELD_IMAGE_DATE.img.gz,\
ROCKNIX-H700.aarch64-$UMFELD_IMAGE_DATE.img.gz.sha256,\
ROCKNIX-RK3326.aarch64-$UMFELD_IMAGE_DATE-a.img.gz,\
ROCKNIX-RK3326.aarch64-$UMFELD_IMAGE_DATE-a.img.gz.sha256,\
ROCKNIX-RK3326.aarch64-$UMFELD_IMAGE_DATE-b.img.gz,\
ROCKNIX-RK3326.aarch64-$UMFELD_IMAGE_DATE-b.img.gz.sha256\
} $UMFELD_IMAGE_PATH
```

## appendix: configurations

### ROCKNIX Configuration

( generated by `PROJECT=ROCKNIX DEVICE=H700 ARCH=aarch64 ./scripts/image mkimage` )

```
 =================================================================================
 Configuration for ROCKNIX (community)
 =================================================================================

 Buildsystem configuration:
 ======================================================
 - CPU:					 cortex-a53
 - Kernel Architecture:			 arm64
 - Userland Architecture:		 aarch64
 - CPU features:			 64bit neon
 - LTO (Link Time Optimization) support: yes
 - GOLD (Google Linker) Support:	 yes
 - MOLD (Modern Linker) Support:
 - Default Linker:
 - Accelerated arm libc functions:
 - LLVM support:			 no
 - DEBUG:				 no
 - CFLAGS:				  -mno-outline-atomics -march=armv8-a+crc+fp+simd -mtune=cortex-a53 -mabi=lp64 -Wno-psabi -Wall -pipe  -O2 -fomit-frame-pointer -DNDEBUG
 - LDFLAGS:				 -march=armv8-a+crc+fp+simd -mtune=cortex-a53 -Wl,--as-needed -fuse-ld=bfd
 - Local Ccache:			 no
 - CONFIG_SHELL:			 /bin/dash

 Misc. hardware configuration:
 ======================================================
 - ALSA support:
 - Pulseaudio support:
 - Bluetooth support:			 yes

 Image Filesystems:
 ======================================================
 - Flash Size (MiB): 			 2048
 - Storage Size (MiB): 			 32
 - SquashFS Compression Method: 	 lzo

 Misc. Filesystems:
 ======================================================
 - Swap Support:			 yes
   - Swapfile default size:

 Network service configuration:
 ======================================================
 - Avahi (Zeroconf) support:		 yes
 - NFS mounting support:		 yes
 - SAMBA mounting support:		 no
 - SAMBA server support:		 yes
 - SFTP server support:			 yes
 - OpenVPN support:			 no
 - WireGuard support:			 yes

 Graphic configuration:
 ======================================================
 - Graphic Drivers:			 panfrost
 - Display Server:			 wl
 - Window Manager / Compositor:		 swaywm-env
 - OpenGL (GLX) support (provider):	 yes (mesa)
 - OpenGL ES support (provider):	 yes (mesa)
 - Vulkan API support (provider):	 no

 Video Acceleration configuration:
 ======================================================
 - VA-API Support:			 no
 - VDPAU Support:			 no

 OS configuration:
 ======================================================
 - OEM Support:				 no
 - Default ROOT Password:		 rocknix
 - Bootloader:				 u-boot
 - UDevil support:			 yes
 - Installer support:			 no

 =================================================================================
 End Configuration for ROCKNIX
 =================================================================================
```

( generated by `PROJECT=ROCKNIX DEVICE=RK3326 ARCH=aarch64 ./scripts/image mkimage` )

```
 =================================================================================
 Configuration for ROCKNIX (community)
 =================================================================================

 Buildsystem configuration:
 ======================================================
 - CPU:					 cortex-a35
 - Kernel Architecture:			 arm64
 - Userland Architecture:		 aarch64
 - CPU features:			 64bit neon
 - LTO (Link Time Optimization) support: yes
 - GOLD (Google Linker) Support:	 yes
 - MOLD (Modern Linker) Support:
 - Default Linker:
 - Accelerated arm libc functions:
 - LLVM support:			 no
 - DEBUG:				 no
 - CFLAGS:				  -mno-outline-atomics -march=armv8-a+crc+fp+simd -mtune=cortex-a35 -mabi=lp64 -Wno-psabi -Wall -pipe  -O2 -fomit-frame-pointer -DNDEBUG
 - LDFLAGS:				 -march=armv8-a+crc+fp+simd -mtune=cortex-a35 -Wl,--as-needed -fuse-ld=bfd
 - Local Ccache:			 no
 - CONFIG_SHELL:			 /bin/dash

 Misc. hardware configuration:
 ======================================================
 - ALSA support:
 - Pulseaudio support:
 - Bluetooth support:			 yes
 - Include driver:			 RTL8812AU
 - Include driver:			 RTL8814AU
 - Include driver:			 RTL8821AU
 - Include driver:			 RTL8821CU
 - Include driver:			 RTL88x2BU
 - Include driver:			 RTL8851BU
 - Include driver:			 mali-bifrost
 - Include firmware:			 esp8089-firmware

 Image Filesystems:
 ======================================================
 - Flash Size (MiB): 			 2048
 - Storage Size (MiB): 			 32
 - SquashFS Compression Method: 	 lzo

 Misc. Filesystems:
 ======================================================
 - Swap Support:			 yes
   - Swapfile default size:

 Network service configuration:
 ======================================================
 - Avahi (Zeroconf) support:		 yes
 - NFS mounting support:		 yes
 - SAMBA mounting support:		 no
 - SAMBA server support:		 yes
 - SFTP server support:			 yes
 - OpenVPN support:			 no
 - WireGuard support:			 yes

 Graphic configuration:
 ======================================================
 - Graphic Drivers:			 mali panfrost
 - Display Server:			 wl
 - Window Manager / Compositor:		 swaywm-env
 - OpenGL (GLX) support (provider):	 yes (mesa)
 - OpenGL ES support (provider):	 yes (mesa)
 - Vulkan API support (provider):	 no

 Video Acceleration configuration:
 ======================================================
 - VA-API Support:			 no
 - VDPAU Support:			 no

 OS configuration:
 ======================================================
 - OEM Support:				 no
 - Default ROOT Password:		 rocknix
 - Bootloader:				 u-boot
 - UDevil support:			 yes
 - Installer support:			 no
 - Include package:			 device-switch
 - Include package:			 libmali
 - Include package:			 generic-dsi

 =================================================================================
 End Configuration for ROCKNIX
 =================================================================================
```

### SDL Configuration

generated by `PROJECT=ROCKNIX DEVICE=H700 ARCH=aarch64 ./scripts/build SDL3`:

```
-- SDL3 was configured with the following options:
--
-- Platform: Linux-1
-- 64-bit:   TRUE
-- Compiler: /mnt/rocknix/distribution/build.ROCKNIX-H700.aarch64/toolchain/bin/aarch64-rocknix-linux-gnu-gcc
-- Revision: SDL-release-3.4.2-0-g683181b47
-- Vendor:
--
-- Subsystems:
--   Audio:    ON
--   Video:    ON
--   GPU:      ON
--   Render:   ON
--   Camera:   ON
--   Joystick: ON
--   Haptic:   ON
--   Hidapi:   ON
--   Power:    ON
--   Sensor:   ON
--   Dialog:   ON
--   Tray:     ON
--
-- Options:
--   SDL_ALSA                    (Wanted: ON): ON
--   SDL_ALSA_SHARED             (Wanted: ON): OFF
--   SDL_ALTIVEC                 (Wanted: OFF): OFF
--   SDL_ARMNEON                 (Wanted: ON): ON
--   SDL_ASAN                    (Wanted: OFF): OFF
--   SDL_ASSEMBLY                (Wanted: ON): ON
--   SDL_ASSERTIONS              (Wanted: auto): auto
--   SDL_AVX                     (Wanted: OFF): OFF
--   SDL_AVX2                    (Wanted: OFF): OFF
--   SDL_AVX512F                 (Wanted: OFF): OFF
--   SDL_BACKGROUNDING_SIGNAL    (Wanted: OFF): OFF
--   SDL_CCACHE                  (Wanted: OFF): OFF
--   SDL_CLANG_TIDY              (Wanted: OFF): OFF
--   SDL_CLOCK_GETTIME           (Wanted: OFF): OFF
--   SDL_COCOA                   (Wanted: OFF): OFF
--   SDL_DBUS                    (Wanted: OFF): OFF
--   SDL_DEPS_SHARED             (Wanted: ON): OFF
--   SDL_DIRECTX                 (Wanted: OFF): OFF
--   SDL_DISKAUDIO               (Wanted: OFF): OFF
--   SDL_DLOPEN_NOTES            (Wanted: ON): ON
--   SDL_DUMMYAUDIO              (Wanted: OFF): OFF
--   SDL_DUMMYCAMERA             (Wanted: OFF): OFF
--   SDL_DUMMYVIDEO              (Wanted: OFF): OFF
--   SDL_EXAMPLES                (Wanted: OFF): OFF
--   SDL_EXAMPLES_LINK_SHARED    (Wanted: ON): OFF
--   SDL_FOREGROUNDING_SIGNAL    (Wanted: OFF): OFF
--   SDL_FRIBIDI                 (Wanted: OFF): OFF
--   SDL_FRIBIDI_SHARED          (Wanted: OFF): OFF
--   SDL_GCC_ATOMICS             (Wanted: ON): ON
--   SDL_HIDAPI                  (Wanted: ON): ON
--   SDL_HIDAPI_JOYSTICK         (Wanted: ON): ON
--   SDL_HIDAPI_LIBUSB           (Wanted: OFF): OFF
--   SDL_HIDAPI_LIBUSB_SHARED    (Wanted: OFF): OFF
--   SDL_IBUS                    (Wanted: OFF): OFF
--   SDL_INSTALL                 (Wanted: ON): OFF
--   SDL_INSTALL_TESTS           (Wanted: OFF): OFF
--   SDL_JACK                    (Wanted: OFF): OFF
--   SDL_JACK_SHARED             (Wanted: OFF): OFF
--   SDL_KMSDRM                  (Wanted: ON): ON
--   SDL_KMSDRM_SHARED           (Wanted: ON): OFF
--   SDL_LASX                    (Wanted: OFF): OFF
--   SDL_LIBC                    (Wanted: ON): ON
--   SDL_LIBICONV                (Wanted: OFF): OFF
--   SDL_LIBTHAI                 (Wanted: OFF): OFF
--   SDL_LIBTHAI_SHARED          (Wanted: OFF): OFF
--   SDL_LIBUDEV                 (Wanted: ON): ON
--   SDL_LIBURING                (Wanted: ON): OFF
--   SDL_LSX                     (Wanted: OFF): OFF
--   SDL_METAL                   (Wanted: OFF): OFF
--   SDL_MMX                     (Wanted: OFF): OFF
--   SDL_OFFSCREEN               (Wanted: OFF): OFF
--   SDL_OPENGL                  (Wanted: ON): ON
--   SDL_OPENGLES                (Wanted: ON): ON
--   SDL_OPENVR                  (Wanted: OFF): OFF
--   SDL_OSS                     (Wanted: OFF): OFF
--   SDL_PIPEWIRE                (Wanted: ON): ON
--   SDL_PIPEWIRE_SHARED         (Wanted: ON): ON
--   SDL_PTHREADS                (Wanted: ON): ON
--   SDL_PTHREADS_SEM            (Wanted: ON): ON
--   SDL_PULSEAUDIO              (Wanted: ON): ON
--   SDL_PULSEAUDIO_SHARED       (Wanted: ON): ON
--   SDL_RENDER_D3D              (Wanted: OFF): OFF
--   SDL_RENDER_D3D11            (Wanted: OFF): OFF
--   SDL_RENDER_D3D12            (Wanted: OFF): OFF
--   SDL_RENDER_GPU              (Wanted: ON): OFF
--   SDL_RENDER_METAL            (Wanted: OFF): OFF
--   SDL_RENDER_VULKAN           (Wanted: OFF): OFF
--   SDL_ROCKCHIP                (Wanted: ON): OFF
--   SDL_RPATH                   (Wanted: OFF): OFF
--   SDL_RPI                     (Wanted: OFF): OFF
--   SDL_SNDIO                   (Wanted: OFF): OFF
--   SDL_SNDIO_SHARED            (Wanted: OFF): OFF
--   SDL_SSE                     (Wanted: OFF): OFF
--   SDL_SSE2                    (Wanted: OFF): OFF
--   SDL_SSE3                    (Wanted: OFF): OFF
--   SDL_SSE4_1                  (Wanted: OFF): OFF
--   SDL_SSE4_2                  (Wanted: OFF): OFF
--   SDL_SYSTEM_ICONV            (Wanted: ON): ON
--   SDL_TESTS                   (Wanted: OFF): OFF
--   SDL_TESTS_LINK_SHARED       (Wanted: ON): OFF
--   SDL_UNINSTALL               (Wanted: ON): ON
--   SDL_VIRTUAL_JOYSTICK        (Wanted: ON): ON
--   SDL_VIVANTE                 (Wanted: OFF): OFF
--   SDL_VULKAN                  (Wanted: OFF): OFF
--   SDL_WASAPI                  (Wanted: OFF): OFF
--   SDL_WAYLAND                 (Wanted: ON): ON
--   SDL_WAYLAND_LIBDECOR        (Wanted: OFF): OFF
--   SDL_WAYLAND_LIBDECOR_SHARED (Wanted: OFF): OFF
--   SDL_WAYLAND_SHARED          (Wanted: ON): ON
--   SDL_X11                     (Wanted: OFF): OFF
--   SDL_X11_SHARED              (Wanted: OFF): OFF
--   SDL_X11_XCURSOR             (Wanted: OFF): OFF
--   SDL_X11_XDBE                (Wanted: OFF): OFF
--   SDL_X11_XFIXES              (Wanted: OFF): OFF
--   SDL_X11_XINPUT              (Wanted: OFF): OFF
--   SDL_X11_XRANDR              (Wanted: OFF): OFF
--   SDL_X11_XSCRNSAVER          (Wanted: OFF): OFF
--   SDL_X11_XSHAPE              (Wanted: OFF): OFF
--   SDL_X11_XSYNC               (Wanted: OFF): OFF
--   SDL_X11_XTEST               (Wanted: OFF): OFF
--   SDL_XINPUT                  (Wanted: OFF): OFF
--
--  Build Shared Library: ON
--  Build Static Library: OFF
```

generated by `PROJECT=ROCKNIX DEVICE=RK3326 ARCH=aarch64 ./scripts/build SDL3`:

```
-- SDL3 was configured with the following options:
--
-- Platform: Linux-1
-- 64-bit:   TRUE
-- Compiler: /mnt/rocknix/distribution/build.ROCKNIX-RK3326.aarch64/toolchain/bin/aarch64-rocknix-linux-gnu-gcc
-- Revision: SDL-release-3.4.2-0-g683181b47
-- Vendor:
--
-- Subsystems:
--   Audio:    ON
--   Video:    ON
--   GPU:      ON
--   Render:   ON
--   Camera:   ON
--   Joystick: ON
--   Haptic:   ON
--   Hidapi:   ON
--   Power:    ON
--   Sensor:   ON
--   Dialog:   ON
--   Tray:     ON
--
-- Options:
--   SDL_ALSA                    (Wanted: ON): ON
--   SDL_ALSA_SHARED             (Wanted: ON): OFF
--   SDL_ALTIVEC                 (Wanted: OFF): OFF
--   SDL_ARMNEON                 (Wanted: ON): ON
--   SDL_ASAN                    (Wanted: OFF): OFF
--   SDL_ASSEMBLY                (Wanted: ON): ON
--   SDL_ASSERTIONS              (Wanted: auto): auto
--   SDL_AVX                     (Wanted: OFF): OFF
--   SDL_AVX2                    (Wanted: OFF): OFF
--   SDL_AVX512F                 (Wanted: OFF): OFF
--   SDL_BACKGROUNDING_SIGNAL    (Wanted: OFF): OFF
--   SDL_CCACHE                  (Wanted: OFF): OFF
--   SDL_CLANG_TIDY              (Wanted: OFF): OFF
--   SDL_CLOCK_GETTIME           (Wanted: OFF): OFF
--   SDL_COCOA                   (Wanted: OFF): OFF
--   SDL_DBUS                    (Wanted: OFF): OFF
--   SDL_DEPS_SHARED             (Wanted: ON): OFF
--   SDL_DIRECTX                 (Wanted: OFF): OFF
--   SDL_DISKAUDIO               (Wanted: OFF): OFF
--   SDL_DLOPEN_NOTES            (Wanted: ON): ON
--   SDL_DUMMYAUDIO              (Wanted: OFF): OFF
--   SDL_DUMMYCAMERA             (Wanted: OFF): OFF
--   SDL_DUMMYVIDEO              (Wanted: OFF): OFF
--   SDL_EXAMPLES                (Wanted: OFF): OFF
--   SDL_EXAMPLES_LINK_SHARED    (Wanted: ON): OFF
--   SDL_FOREGROUNDING_SIGNAL    (Wanted: OFF): OFF
--   SDL_FRIBIDI                 (Wanted: OFF): OFF
--   SDL_FRIBIDI_SHARED          (Wanted: OFF): OFF
--   SDL_GCC_ATOMICS             (Wanted: ON): ON
--   SDL_HIDAPI                  (Wanted: ON): ON
--   SDL_HIDAPI_JOYSTICK         (Wanted: ON): ON
--   SDL_HIDAPI_LIBUSB           (Wanted: OFF): OFF
--   SDL_HIDAPI_LIBUSB_SHARED    (Wanted: OFF): OFF
--   SDL_IBUS                    (Wanted: OFF): OFF
--   SDL_INSTALL                 (Wanted: ON): OFF
--   SDL_INSTALL_TESTS           (Wanted: OFF): OFF
--   SDL_JACK                    (Wanted: OFF): OFF
--   SDL_JACK_SHARED             (Wanted: OFF): OFF
--   SDL_KMSDRM                  (Wanted: ON): ON
--   SDL_KMSDRM_SHARED           (Wanted: ON): OFF
--   SDL_LASX                    (Wanted: OFF): OFF
--   SDL_LIBC                    (Wanted: ON): ON
--   SDL_LIBICONV                (Wanted: OFF): OFF
--   SDL_LIBTHAI                 (Wanted: OFF): OFF
--   SDL_LIBTHAI_SHARED          (Wanted: OFF): OFF
--   SDL_LIBUDEV                 (Wanted: ON): ON
--   SDL_LIBURING                (Wanted: ON): OFF
--   SDL_LSX                     (Wanted: OFF): OFF
--   SDL_METAL                   (Wanted: OFF): OFF
--   SDL_MMX                     (Wanted: OFF): OFF
--   SDL_OFFSCREEN               (Wanted: OFF): OFF
--   SDL_OPENGL                  (Wanted: ON): ON
--   SDL_OPENGLES                (Wanted: ON): ON
--   SDL_OPENVR                  (Wanted: OFF): OFF
--   SDL_OSS                     (Wanted: OFF): OFF
--   SDL_PIPEWIRE                (Wanted: ON): ON
--   SDL_PIPEWIRE_SHARED         (Wanted: ON): ON
--   SDL_PTHREADS                (Wanted: ON): ON
--   SDL_PTHREADS_SEM            (Wanted: ON): ON
--   SDL_PULSEAUDIO              (Wanted: ON): ON
--   SDL_PULSEAUDIO_SHARED       (Wanted: ON): ON
--   SDL_RENDER_D3D              (Wanted: OFF): OFF
--   SDL_RENDER_D3D11            (Wanted: OFF): OFF
--   SDL_RENDER_D3D12            (Wanted: OFF): OFF
--   SDL_RENDER_GPU              (Wanted: ON): OFF
--   SDL_RENDER_METAL            (Wanted: OFF): OFF
--   SDL_RENDER_VULKAN           (Wanted: OFF): OFF
--   SDL_ROCKCHIP                (Wanted: ON): ON
--   SDL_RPATH                   (Wanted: OFF): OFF
--   SDL_RPI                     (Wanted: OFF): OFF
--   SDL_SNDIO                   (Wanted: OFF): OFF
--   SDL_SNDIO_SHARED            (Wanted: OFF): OFF
--   SDL_SSE                     (Wanted: OFF): OFF
--   SDL_SSE2                    (Wanted: OFF): OFF
--   SDL_SSE3                    (Wanted: OFF): OFF
--   SDL_SSE4_1                  (Wanted: OFF): OFF
--   SDL_SSE4_2                  (Wanted: OFF): OFF
--   SDL_SYSTEM_ICONV            (Wanted: ON): ON
--   SDL_TESTS                   (Wanted: OFF): OFF
--   SDL_TESTS_LINK_SHARED       (Wanted: ON): OFF
--   SDL_UNINSTALL               (Wanted: ON): ON
--   SDL_VIRTUAL_JOYSTICK        (Wanted: ON): ON
--   SDL_VIVANTE                 (Wanted: OFF): OFF
--   SDL_VULKAN                  (Wanted: OFF): OFF
--   SDL_WASAPI                  (Wanted: OFF): OFF
--   SDL_WAYLAND                 (Wanted: ON): ON
--   SDL_WAYLAND_LIBDECOR        (Wanted: OFF): OFF
--   SDL_WAYLAND_LIBDECOR_SHARED (Wanted: OFF): OFF
--   SDL_WAYLAND_SHARED          (Wanted: ON): ON
--   SDL_X11                     (Wanted: OFF): OFF
--   SDL_X11_SHARED              (Wanted: OFF): OFF
--   SDL_X11_XCURSOR             (Wanted: OFF): OFF
--   SDL_X11_XDBE                (Wanted: OFF): OFF
--   SDL_X11_XFIXES              (Wanted: OFF): OFF
--   SDL_X11_XINPUT              (Wanted: OFF): OFF
--   SDL_X11_XRANDR              (Wanted: OFF): OFF
--   SDL_X11_XSCRNSAVER          (Wanted: OFF): OFF
--   SDL_X11_XSHAPE              (Wanted: OFF): OFF
--   SDL_X11_XSYNC               (Wanted: OFF): OFF
--   SDL_X11_XTEST               (Wanted: OFF): OFF
--   SDL_XINPUT                  (Wanted: OFF): OFF
--
--  Build Shared Library: ON
--  Build Static Library: OFF
```