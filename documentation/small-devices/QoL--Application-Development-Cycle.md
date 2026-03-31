# Quality of Life (QoL): Application Development Cycle

the following scripts can be used to make the development cycle a bit smoother.

> [!NOTE] On a Personal Note
> i usually create the four scripts in my application folder. make all scripts executable `chmod +x *.sh`, then i `source env.sh` once, run `./configure.sh` whenever i change the CMake script, and concatenate and run `./build.sh && ./run.sh` when i develop an application.
> PS make sure to adapt values in `env.sh` accordingly and also source to the SDKs environment variables with `source /path/to/umfeld-sdk/env.sh`

```sh
source env.sh # run once per session
./configure.sh
./build.sh      # also uploads
./run.sh
```

`env.sh`:

```sh
# source with `source env.sh` ( do not run script )
export HANDHELD_IP=192.168.178.4
export ARCH=H700  # RK3326
export BUILD_FOLDER=cmake-build-rocknix-$ARCH
export APP_NAME=handheld
export APP_PATH_REMOTE=/roms/umfeld
```

`configure.sh`:

```sh
#!/bin/zsh
ssh root@$HANDHELD_IP "mkdir -p $APP_PATH_REMOTE"
cmake -B $BUILD_FOLDER -DCMAKE_TOOLCHAIN_FILE="$UMFELD_TOOLCHAIN_FILE" -DCMAKE_SYSROOT="$UMFELD_SYSROOT"
```

`build.sh`:

```sh
#!/bin/zsh
cmake --build $BUILD_FOLDER --parallel
aarch64-unknown-linux-gnu-strip --strip-unneeded ./$BUILD_FOLDER/$APP_NAME
scp ./$BUILD_FOLDER/$APP_NAME root@$HANDHELD_IP:$APP_PATH_REMOTE
```

`run.sh`:

```sh
#!/bin/zsh
ssh -t root@$HANDHELD_IP "exec bash -l -c '$APP_PATH_REMOTE/$APP_NAME'"
```

<!--
only works on H700:

```sh
ssh -t root@$HANDHELD_IP "
export XDG_RUNTIME_DIR=/run/0-runtime-dir
export WAYLAND_DISPLAY=wayland-1
export SDL_VIDEODRIVER=wayland
export SDL_AUDIODRIVER=pulse
$APP_PATH_REMOTE/$APP_NAME
"
```
-->

helpful commands ( usually only need to be run once ):

```sh
# run this to clean up know hosts
ssh-keygen -R $HANDHELD_IP
# copy certificate to handheld for passwordless SSH
ssh-copy-id root@$HANDHELD_IP # password: rocknix
```