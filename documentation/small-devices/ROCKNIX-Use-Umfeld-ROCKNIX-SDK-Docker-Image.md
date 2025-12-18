# Umfeld / Small Devices / ROCKNIX Use Umfeld ROCKNIX SDK Docker Image

Below is a minimal, practical Umfeld ROCKNIX SDK that can be used to cross-compile *Umfeld* apps in Docker.

## Use Umfeld ROCKNIX SDK Docker Image

the following commands assume that the image is tagged with `ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700`.

load docker image from registry:

```sh
docker pull --platform linux/amd64 \
  ghcr.io/dennisppaul/rocknix-sdk:2025.12-h700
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

*binary* ends up in local `./build/` folder. 

note, when working with PorrtMaster, that *binary* is what usually replaces the `portexecutable.aarch64` in the PortMaster package.

note, when trying to build examples from the `umfeld-examples` repository, each `CMakeLists.txt` needs to modify the `UMFELD_PATH` as well as the OpenGL version:

```cmake
set(UMFELD_PATH "/deps/umfeld")
set(UMFELD_OPENGL_VERSION "OPENGL_ES_3_0")
```

---

## TODO

- [ ] handle `umfeld` location in docker better ( e.g include entire tree with application and umfeld )!
- [ ] make build project smoother: create, clean, build, upload, …
- [ ] e.g upload binary to device with `scp ./build/minimal root@192.168.178.47:/storage/roms/ports/hello-app/portexecutable.aarch64` or `rsync -av --delete ./build/minimal root@192.168.178.47:/storage/roms/ports/hello-app/portexecutable.aarch64`
    - [ ] outline dev process: it is e.g also possible to ssh into device and execute locally ( which also gives console logs )
    - [ ] documentation of process: https://codeberg.org/Umfeld/umfeld/src/branch/main/documentation/small-devices