# Quality of Life (QoL): Application Development Cycle

the following scripts can be used to make the development cycle a bit smoother.

> [!NOTE] On a Personal Note
> i usually create the four scripts in my application folder. make all scripts executable `chmod +x *.sh`, then i `source setup.sh` once, run `./configure.sh` whenever i change the CMake script, and concatenate and run `./build.sh && ./run.sh` when i develop an application. 
> PS make sure to adapt values in `setup.sh` accordingly and also source to the SDKs environment variables with `source /path/to/umfeld-sdk/setup.sh`
8
```sh
source setup.sh # run once per session
./configure.sh
./build.sh      # also uploads
./run.sh
```

`setup.sh`:
```sh
# source with `source setup.sh` ( do not run script )
export HANDHELD_IP=192.168.178.169
export BUILD_FOLDER=cmake-build-rocknix
export APP_NAME=step-sequencer-surface-scanner
export APP_PATH_REMOTE=/roms/ports
```

`configure.sh`:
```sh
cmake -B $BUILD_FOLDER -DCMAKE_TOOLCHAIN_FILE="$UMFELD_TOOLCHAIN_FILE" -DCMAKE_SYSROOT="$UMFELD_SYSROOT"
```

`build.sh`:
```sh
cmake --build $BUILD_FOLDER --parallel
aarch64-unknown-linux-gnu-strip --strip-unneeded ./$BUILD_FOLDER/$APP_NAME
scp ./$BUILD_FOLDER/$APP_NAME root@$HANDHELD_IP:$APP_PATH_REMOTE
```

`run.sh`:
```sh
ssh -t root@$HANDHELD_IP "
export XDG_RUNTIME_DIR=/run/0-runtime-dir
export WAYLAND_DISPLAY=wayland-1
export SDL_VIDEODRIVER=wayland
export SDL_AUDIODRIVER=pulse
$APP_PATH_REMOTE/$APP_NAME
"
```