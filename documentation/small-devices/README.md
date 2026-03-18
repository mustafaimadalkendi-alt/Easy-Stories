# Umfeld / Small Devices

⚠️⚠️⚠️ WARNING ⚠️⚠️⚠️ Umfeld on *Small Devices* is still VERY experimental. the documentation is *porous* at best.

## Quickstart

### Raspberry Pi OS and ArkOS

if you want to build *Umfeld* applications for Raspberry Pi OS ( e.g Raspberry Pi 4, # Raspberry Pi 5, Raspberry Pi Zero ) or ArkOS ( e.g R36S, R36H, R36XX, R36Plus ) the process is quite easy:

1. *burn* custom *Umfeld* image on SD card ( see *OS Images + SDKs Links* )
2. build and run *Umfeld* application on *small device*

### ROCKNIX

ROCKNIX linux supports 

1. *burn* custom *Umfeld* ROCKNIX image on SD Card ( see *OS Images + SDKs Links* )
2. setup *cross compilation* SDK on host machine ( with or without docker )
3. build application on host
4. copy to and run on *small device*
5. distribute applications for *small devices* via *PortMaster*

⚠️NOTE⚠️ before booting ROCKNIX for the first time on R36S devices see [Game Console R35S/R36S / New displays (R36s of year 2024)](https://rocknix.org/devices/unbranded/game-console-r35s-r36s/#new-displays-r36s-of-year-2024) )

⚠️NOTE⚠️ before booting ROCKNIX for the first time on Anbernic devices see [Anbernic H700 installation guide](https://rocknix.org/configure/h700-installation/)  

## Setting up Cross Compilation SDK on macOS

1. download Umfeld SDK ( see *OS Images + SDKs Links* )
2. unpack archive
3. open console and set Umfeld SDK environment variables manually or by sourcing `setup.sh` from SDK folder
4. navigate to project folder
5. configure CMake project with *toolchain* and *sysroot*
6. build CMake project
7. copy binary to small device with `scp` and run via `ssh`

```sh
PATH_TO_SDK="/path/to/sdk"
PATH_TO_PROJECT="/path/to/project"
source $PATH_TO_SDK/setup.sh
cd $PATH_TO_PROJECT
cmake -B build \
    -DCMAKE_TOOLCHAIN_FILE="$UMFELD_TOOLCHAIN_FILE" \
    -DCMAKE_SYSROOT="$UMFELD_SYSROOT"
cmake --build build --parallel
```

for a more extensive explanation see [Cross-Compiling-Umfeld-Applications-on-macOS](Cross-Compiling-Umfeld-Applications-on-macOS.md). 

for building in a Docker container see [Cross-Compiling-Umfeld-Applications-with-Docker-Image](Cross-Compiling-Umfeld-Applications-with-Docker-Image.md).

## OS Images + SDKs Links

the following OS Disk Images and SDKs are available:

| IMAGE                                             | SHORT LINK                             |
| ------------------------------------------------- | -------------------------------------- |
| Umfeld RPI OS                                     | https://d3-is.de/umfeld-rpi            |
| Umfeld RPI OS 32-bit                              | http://dm-hb.de/umfeld-rpi-32          |
| Umfeld RPI OS Lite                                | https://d3-is.de/umfeld-rpi-lite       |
| Umfeld RPI OS SDK                                 | http://dm-hb.de/umfeld-rpios-sdk       |
| Umfeld ROCKNIX H700                               | https://d3-is.de/umfeld-ROCKNIX-H700   |
| Umfeld ROCKNIX RK3326                             | https://d3-is.de/umfeld-ROCKNIX-RK3326 |
| Umfeld ROCKNIX SDK                                | http://dm-hb.de/umfeld-rocknix-sdk     |
| Umfeld ROCKNIX Development Environment ( Docker ) | http://dm-hb.de/umfeld-rocknix-docker  |

## Small Device Specifications

| Device                          | SoC         | Display    | WiFi    | Image                                        |
| ------------------------------- | ----------- | ---------- | ------- | -------------------------------------------- |
| Raspberry Pi 4 Model B          | BCM2711     | variable   | YES     | https://d3-is.de/umfeld-rpi [^1]             |
| Raspberry Pi 400                | BCM2711     | variable   | YES     | https://d3-is.de/umfeld-rpi [^1]             |
| RPI CM4 ( clockwork: uConsole ) | BCM2711     | 1280×720px | YES     | https://d3-is.de/umfeld-rpi [^1]             |
| Raspberry Pi Zero               | BCM2835     | variable   | NO [^5] | https://d3-is.de/umfeld-rpi [^1]             |
| Raspberry Pi 1 Mod. B           | BCM2835     | variable   | NO [^5] | ( on request )                               |
| Anbernic R40XXV                 | H700        | 640×480px  | YES     | https://d3-is.de/umfeld-ROCKNIX-H700   [^2]  |
| Anbernic RG351P                 | RK3326 [^3] | 480×320px  | NO [^5] | https://d3-is.de/umfeld-ROCKNIX-RK3326       |
| R40XXS                          | RK3326 [^3] | 1024×768px | YES     | https://d3-is.de/umfeld-ROCKNIX-RK3326 [^4]  |
| R36S                            | RK3326 [^3] | 640×480px  | NO [^5] | https://d3-is.de/umfeld-ROCKNIX-RK3326 [^4]  |
| R36XX                           | RK3326 [^3] | 640×480px  | YES     | https://d3-is.de/umfeld-ROCKNIX-RK3326 [^4]  |
| R36H                            | RK3326 [^3] | 640×480px  | NO [^5] | https://d3-is.de/umfeld-ROCKNIX-RK3326 [^4]  |

[^1]: for *Raspberry Pi* devices, a [*lite*](https://d3-is.de/umfeld-rpi-lite) version is available without a *Desktop GUI*.
[^2]: requires modification after copying to SD Card but BEFORE first boot. see [Anbernic H700 installation guide](https://rocknix.org/configure/h700-installation/)
[^3]: RK3326 devices also supports ArkOS ( image with pre-installed *Umfeld* available on request )
[^4]: may require modification after copying to SD Card but BEFORE first boot. see [Game Console R35S/R36S / New displays (R36s of year 2024)](https://rocknix.org/devices/unbranded/game-console-r35s-r36s/#new-displays-r36s-of-year-2024)
[^5]: no built in WiFi, but can be facilitated via USB dongle.
