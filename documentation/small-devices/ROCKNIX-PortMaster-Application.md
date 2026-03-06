# Umfeld / Small Devices / ROCKNIX PortMaster Application

this article describes how to create and install an example *Umfeld* application for PortMaster. 

example application structure ( for `aarch64`, after build ):

```
my-app/
├── cmake-build-rocknix-H700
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
export HANDHELD_IP=192.168.178.4
export ARCH=aarch64
export DEVICE=H700  # RK3326
export BUILD_FOLDER=cmake-build-rocknix-$DEVICE
export APP_NAME=handheld
export BINARY_PATH=./$BUILD_FOLDER/$APP_NAME
```

```sh
mkdir -p $APP_NAME-pkg/$APP_NAME
cp $BINARY_PATH ./$APP_NAME-pkg/$APP_NAME/portexecutable.$ARCH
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
    "title": "$APP_NAME",
    "desc": "An Umfeld application called $APP_NAME",
    "inst": "Ready to run.",
    "genres": [ "demo" ],
    "image": {
        "screenshot": "screenshot.png",
        "covers": [],
        "thumbnail": null,
        "video": null
    },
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
    <image>./$APP_NAME/screenshot.png</image>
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

update just the binary after installation with: `scp $BUILD_FOLDER/$APP_NAME root@$HANDHELD_IP:/roms/ports/$APP_NAME/portexecutable.$ARCH`

note, that in ROCKNIX PortMaster needs to be setup first under `Tools > PortMaster`. after installing the first port, EmulationStation needs to be restarted for the `PORTS` application to appear in the chooser.
