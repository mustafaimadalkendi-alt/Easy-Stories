# Umfeld / Small Devices / ROCKNIX PortMaster Application

this article describes how to create and install an example *Umfeld* application in PortMaster.

example application structure ( for `aarch64`, after build ):

```
my-app/
├── build
│   ├── ...
│   └── my-app
├── CMakeLists.txt
├── my-app-pkg
│   ├── my-app
│   │   ├── gameinfo.xml
│   │   ├── portexecutable.aarch64
│   │   ├── port.json
│   │   ├── README.md
│   │   └── screenshot.png
│   ├── my-app.sh
│   └── my-app.zip
└── main.cpp
```

environment variables:

```sh
export PROJECT=ROCKNIX
export DEVICE=H700 # or RK3326
export ARCH=aarch64
export ROCKNIX_PATH=/mnt/rocknix/distribution
export ROCKNIX_DEV_PATH=$ROCKNIX_PATH/tmp # visible to docker shell if in ROCKNIX_PATH 
export ROCKNIX_TC=$ROCKNIX_PATH/build.ROCKNIX-${DEVICE}.${ARCH}/toolchain
export SYSROOT=$ROCKNIX_PATH/build.ROCKNIX-${DEVICE}.${ARCH}/toolchain/$ARCH-rocknix-linux-gnu/sysroot
export PKG_CONFIG_SYSROOT_DIR="$SYSROOT"
export PKG_CONFIG_LIBDIR="$SYSROOT/usr/lib/pkgconfig:$SYSROOT/usr/share/pkgconfig"
#unset PKG_CONFIG_PATH
#unset PKG_CONFIG_DIR
export PATH="$ROCKNIX_TC/bin:$PATH"
export CC=$ARCH-rocknix-linux-gnu-gcc
export CXX=$ARCH-rocknix-linux-gnu-g++
export HANDHELD_IP=192.168.178.6
export APP_NAME=hello-app
```

create toolchain file once:

```sh
cat > $ROCKNIX_PATH/rocknix-aarch64.cmake << EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR $ARCH)

# SYSROOT + toolchain path from environment
set(CMAKE_SYSROOT \$ENV{SYSROOT})

set(CMAKE_C_COMPILER   $ARCH-rocknix-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER $ARCH-rocknix-linux-gnu-g++)

# Make CMake search inside sysroot first
set(CMAKE_FIND_ROOT_PATH \${CMAKE_SYSROOT})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Make pkg-config sysroot-aware (critical)
set(ENV{PKG_CONFIG_SYSROOT_DIR} "\${CMAKE_SYSROOT}")
set(ENV{PKG_CONFIG_LIBDIR} "\${CMAKE_SYSROOT}/usr/lib/pkgconfig:\${CMAKE_SYSROOT}/usr/share/pkgconfig")
set(ENV{PKG_CONFIG_PATH} "")
set(ENV{PKG_CONFIG_DIR} "")
EOF
```

```sh
mkdir -p $ROCKNIX_DEV_PATH/$APP_NAME
cd $ROCKNIX_DEV_PATH/$APP_NAME

cat > CMakeLists.txt << EOF
cmake_minimum_required(VERSION 3.12)

project($APP_NAME)
set(UMFELD_PATH "\${CMAKE_CURRENT_SOURCE_DIR}/../../umfeld/umfeld") # set path to umfeld library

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

cat > main.cpp << EOF
#include "Umfeld.h"

using namespace umfeld;

const color_t light_green = color(171, 255, 0);
const color_t soft_red    = color(255, 63, 89);

void settings() {
    size(640, 480);
}

void setup() {
    strokeWeight(8);
    noStroke();
}

void draw() {
    background(216);
    const float size = 100.0;
    const float x    = width / 2.0;
    const float y    = height / 2.0;
    fill(soft_red);
    circle(x - size * 2.2f, y + size, size);
    fill(light_green);
    circle(x - size, y + size, size);
}
EOF

export CCACHE_DISABLE=1 # TODO 
cd $ROCKNIX_DEV_PATH/$APP_NAME

#  -DCMAKE_SYSROOT="$SYSROOT" \
cmake -B build -S . \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$ROCKNIX_PATH/rocknix-aarch64.cmake \
  -DCMAKE_PREFIX_PATH="$SYSROOT/usr"
cmake --build build -j$(nproc)
file ./build/$APP_NAME

# NOTE to update just the binary after installation with: `scp build/$APP_NAME root@$HANDHELD_IP:/roms/ports/$APP_NAME/portexecutable.$ARCH`

mkdir -p $APP_NAME-pkg/$APP_NAME
cp ./build/$APP_NAME ./$APP_NAME-pkg/$APP_NAME/portexecutable.$ARCH
cd $APP_NAME-pkg

cat > $APP_NAME/port.json << EOF
{
  "version": 2,
  "name": "$APP_NAME.zip",
  "items": [
    "$APP_NAME.sh",
    "$APP_NAME"
  ],
  "items_opt": null,
  "attr": {
    "title": "$APP_NAME Application",
    "desc": "An Umfeld application called $APP_NAME",
    "inst": "Ready to run.",
    "genres": [ "demo" ],
    "porter": [ "Dennis P Paul" ],
    "image": {},
    "rtr": true,
    "runtime": null,
    "reqs": [],
    "arch": [ "$ARCH" ]
  }
}
EOF

cat > $APP_NAME/README.md << EOF
An Umfeld application called $APP_NAME.
EOF

cat > $APP_NAME/gameinfo.xml << EOF
<?xml version="1.0" encoding="utf-8"?>
<gameList>
  <game>
    <path>./$APP_NAME.sh</path>
    <name>$APP_NAME Application</name>
    <image>./screenshot.png</image>
    <desc>An Umfeld application called $APP_NAME</desc>
  </game>
</gameList>
EOF

convert -size 640x480 xc:black $APP_NAME/screenshot.png 2>/dev/null || \
touch $APP_NAME/screenshot.png

cat > $APP_NAME.sh << EOF
#!/bin/bash
# PORTMASTER: $APP_NAME.zip, $APP_NAME.sh

XDG_DATA_HOME=\${XDG_DATA_HOME:-\$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "\$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="\$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

source \$controlfolder/control.txt
[ -f "\${controlfolder}/mod_\${CFW_NAME}.txt" ] && source "\${controlfolder}/mod_\${CFW_NAME}.txt"
get_controls

GAMEDIR="/\$directory/ports/$APP_NAME"

> "\$GAMEDIR/log.txt" && exec > >(tee "\$GAMEDIR/log.txt") 2>&1

cd "\$GAMEDIR" || exit 1

export SDL_VIDEODRIVER=wayland     # force wayland output
export SDL_RENDER_DRIVER=opengles2 # explicit render driver is required on RK3326 devices

./portexecutable.\${DEVICE_ARCH}

pm_finish
EOF

chmod +x $APP_NAME.sh
zip -r $APP_NAME.zip $APP_NAME $APP_NAME.sh
scp $APP_NAME.zip root@$HANDHELD_IP:/roms/ports/PortMaster/autoinstall/ # password: rocknix
```
