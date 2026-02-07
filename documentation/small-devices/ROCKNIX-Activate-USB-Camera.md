# Umfeld / Small Devices / ROCKNIX Activate USB Camera

this article describes how to modify the ROCKNIX kernel so that i can mount USB cameras.

```sh
export ROCKNIX_PATH=/mnt/rocknix/distribution
nano $ROCKNIX_PATH/projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf
```


```sh
@@ -3817,6 +3817,10 @@ CONFIG_MEDIA_SUPPORT=y
 # Media device types
 #
 CONFIG_MEDIA_CAMERA_SUPPORT=y
+CONFIG_VIDEO_DEV=y
+CONFIG_VIDEO_V4L2=y
+CONFIG_VIDEOBUF2_CORE=y
+CONFIG_VIDEOBUF2_VMALLOC=y
 CONFIG_MEDIA_ANALOG_TV_SUPPORT=y
 CONFIG_MEDIA_DIGITAL_TV_SUPPORT=y
 CONFIG_MEDIA_RADIO_SUPPORT=y
@@ -3984,6 +3988,7 @@ CONFIG_VIDEOBUF2_CORE=y
 CONFIG_VIDEOBUF2_V4L2=y
 CONFIG_VIDEOBUF2_MEMOPS=y
 CONFIG_VIDEOBUF2_DMA_CONTIG=y
+CONFIG_VIDEOBUF2_VMALLOC=y
 # end of Media drivers

 #
@@ -5303,6 +5308,12 @@ CONFIG_USB_ACM=m
 CONFIG_USB_WDM=m
 # CONFIG_USB_TMC is not set

+#
+# USB Video Class support (UVC webcams)
+#
+CONFIG_USB_VIDEO_CLASS=y
+CONFIG_USB_VIDEO_CLASS_INPUT_EVDEV=y
+
 #
 # NOTE: USB_STORAGE depends on SCSI but BLK_DEV_SD may also be needed; see USB_STORAGE Help for more info
 #
@@ -5457,7 +5468,8 @@ CONFIG_USB_CONFIGFS_F_FS=y
 # USB Gadget precomposed configurations
 #
 # CONFIG_USB_ZERO is not set
-# CONFIG_USB_AUDIO is not set
+CONFIG_USB_AUDIO=y
+CONFIG_USB_AUDIO_MIDI=y
 # CONFIG_USB_ETH is not set
 # CONFIG_USB_G_NCM is not set
 # CONFIG_USB_GADGETFS is not set
```

then rebuild ROCKNIX:

```sh
cd $ROCKNIX_PATH
rm -rf build.ROCKNIX-H700.a* # better clean option e.g `make clean`?
make docker-image-build
make docker-H700
```

check build:

```sh
cat $ROCKNIX_PATH/build.ROCKNIX-H700.aarch64/build/linux-6.18.4/.config | grep CONFIG_USB_VIDEO_CLASS
```

-------------------------------------------------------------------------------
-------------------------------------------------------------------------------
CLEAN UP
-------------------------------------------------------------------------------
-------------------------------------------------------------------------------

- [ ] @umfeld @handheld ( add to [Create Custom ROCKNIX Image](https://codeberg.org/Umfeld/umfeld/src/branch/main/documentation/small-devices/ROCKNIX-Create-Custom-ROCKNIX-Image.md) ):
    - to add camera support modify `/mnt/rocknix/distribution/projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf` ( e.g for *Anbernic R40XXV* ) ( line numbers might vary slightly )
    ```sh
    3986 CONFIG_VIDEOBUF2_DMA_CONTIG=y
    + CONFIG_VIDEOBUF2_VMALLOC=y
    ```
    +
    ```sh
    5303 # CONFIG_USB_PRINTER is not set
    5304 CONFIG_USB_WDM=m
    5305 # CONFIG_USB_TMC is not set
    +
    +#
    +# USB Video Class support (UVC webcams)
    +#
    +CONFIG_USB_VIDEO_CLASS=y
    +CONFIG_USB_VIDEO_CLASS_INPUT_EVDEV=y
    ```
    +
    ```sh
    5467 # CONFIG_USB_AUDIO is not set
    + CONFIG_USB_AUDIO=y
    + CONFIG_USB_AUDIO_MIDI=y
    ```

1. enables **USB webcams (UVC)**
2. enables **USB MIDI / USB audio**

```sh
*** linux.aarch64.conf.orig   2026-01-25 00:00:00.000000000 +0000
--- linux.aarch64.conf        2026-01-25 00:00:00.000000000 +0000
@@ -3790,6 +3790,10 @@
 #
 # Media device types
 #
 3819 CONFIG_MEDIA_CAMERA_SUPPORT=y
+CONFIG_VIDEO_DEV=y
+CONFIG_VIDEO_V4L2=y
+CONFIG_VIDEOBUF2_CORE=y
+CONFIG_VIDEOBUF2_VMALLOC=y
@@ -5432,6 +5436,10 @@
-# CONFIG_USB_AUDIO is not set
+CONFIG_USB_AUDIO=y
+CONFIG_USB_AUDIO_MIDI=y
```

1. Webcam / UVC
    ```sh
    5314 CONFIG_USB_VIDEO_CLASS=y
    5315 CONFIG_USB_VIDEO_CLASS_INPUT_EVDEV=y
    ```
    - `m` = module; `y` = built-in
    - VMALLOC support is necessary for memory buffers in some USB webcams
2. USB MIDI / Audio
    ```sh
    5473 CONFIG_USB_AUDIO=y
    5474 CONFIG_USB_AUDIO_MIDI=y
    ```
    - guarantees that all USB audio and MIDI devices are immediately supported
    - already have CONFIG_SND_USB_AUDIO=y, CONFIG_SND_RAWMIDI=y, CONFIG_SND_SEQ_MIDI=y.

or after editing:

```sh
dennisppaul@dennisppaul:/mnt/rocknix/distribution$ git diff  projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf
diff --git a/projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf b/projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf
index 3a0d49779c..4e021d5916 100644
--- a/projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf
+++ b/projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf
@@ -3817,6 +3817,10 @@ CONFIG_MEDIA_SUPPORT=y
 # Media device types
 #
 CONFIG_MEDIA_CAMERA_SUPPORT=y
+CONFIG_VIDEO_DEV=y
+CONFIG_VIDEO_V4L2=y
+CONFIG_VIDEOBUF2_CORE=y
+CONFIG_VIDEOBUF2_VMALLOC=y
 CONFIG_MEDIA_ANALOG_TV_SUPPORT=y
 CONFIG_MEDIA_DIGITAL_TV_SUPPORT=y
 CONFIG_MEDIA_RADIO_SUPPORT=y
@@ -3984,6 +3988,7 @@ CONFIG_VIDEOBUF2_CORE=y
 CONFIG_VIDEOBUF2_V4L2=y
 CONFIG_VIDEOBUF2_MEMOPS=y
 CONFIG_VIDEOBUF2_DMA_CONTIG=y
+CONFIG_VIDEOBUF2_VMALLOC=y
 # end of Media drivers

 #
@@ -5303,6 +5308,12 @@ CONFIG_USB_ACM=m
 CONFIG_USB_WDM=m
 # CONFIG_USB_TMC is not set

+#
+# USB Video Class support (UVC webcams)
+#
+CONFIG_USB_VIDEO_CLASS=y
+CONFIG_USB_VIDEO_CLASS_INPUT_EVDEV=y
+
 #
 # NOTE: USB_STORAGE depends on SCSI but BLK_DEV_SD may also be needed; see USB_STORAGE Help for more info
 #
@@ -5457,7 +5468,8 @@ CONFIG_USB_CONFIGFS_F_FS=y
 # USB Gadget precomposed configurations
 #
 # CONFIG_USB_ZERO is not set
-# CONFIG_USB_AUDIO is not set
+CONFIG_USB_AUDIO=y
+CONFIG_USB_AUDIO_MIDI=y
 # CONFIG_USB_ETH is not set
 # CONFIG_USB_G_NCM is not set
 # CONFIG_USB_GADGETFS is not set
```

==check `build.ROCKNIX-H700.aarch64/build/linux-6.18.4/.config` afterward build for flags==

```sh
cat build.ROCKNIX-H700.aarch64/build/linux-6.18.4/.config | grep CONFIG_USB_VIDEO_CLASS
```

## questions

why does this happen during `make install-H700`?

```sh
INSTALL      pulseaudio (target)
[QA CHECK] [pulseaudio] [safe_remove]:
path does not exist: /mnt/rocknix/distribution/build.ROCKNIX-H700.arm/install_pkg/pulseaudio-17.0/usr/lib/cmake
path does not exist: /mnt/rocknix/distribution/build.ROCKNIX-H700.arm/install_pkg/pulseaudio-17.0/usr/lib/pkgconfig
```

this good in SDL3 build

```sh
[308/384] Building C object CMakeFiles/SDL3-shared.dir/src/camera/v4l2/SDL_camera_v4l2.c.o
...
-- Enabled backends:
--   Video drivers: dummy kmsdrm offscreen wayland(dynamic) x11(dynamic)
--   X11 libraries: xcursor xdbe xfixes xinput2 xrandr xshape xsync xtest
--   Render drivers: gpu ogl ogl_es2 vulkan
--   GPU drivers: vulkan
--   Audio drivers: alsa disk dummy pipewire(dynamic) pulseaudio(dynamic)
--   Joystick drivers: hidapi linux virtual
--   Camera drivers: dummy pipewire(dynamic) v4l2
...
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
```

there is some v4l2:

```sh
ile *file, void *fh,
./build.ROCKNIX-H700.aarch64/image/system/lib/modules/6.8.0-88-generic/build/include/media/v4l2-mem2mem.h:                              struct v4l2_buffer *buf);
./build.ROCKNIX-H700.aarch64/image/system/lib/modules/6.8.0-88-generic/build/include/media/v4l2-mem2mem.h:int v4l2_m2m_ioctl_prepare_buf(struct file *file, void *fh,
./build.ROCKNIX-H700.aarch64/image/system/lib/modules/6.8.0-88-generic/build/include/media/v4l2-mem2mem.h:                             struct v4l2_buffer *buf);
./build.ROCKNIX-H700.aarch64/image/system/lib/modules/6.8.0-88-generic/build/include/media/v4l2-mem2mem.h:int v4l2_m2m_ioctl_streamon(struct file *file, void *fh,
./build.ROCKNIX-H700.aarch64/image/system/lib/modules/6.8.0-88-generic/build/include/media/v4l2-mem2mem.h:                              enum v4l2_buf_type type);
...
./build.ROCKNIX-H700.aarch64/install_pkg/linux-6.18.4/usr/lib/kernel-overlays/base/lib/modules/6.18.4/modules.builtin:kernel/drivers/media v4l2-core/v4l2-async.ko
./build.ROCKNIX-H700.aarch64/install_pkg/linux-6.18.4/usr/lib/kernel-overlays/base/lib/modules/6.18.4/modules.builtin:kernel/drivers/media v4l2-core/v4l2-fwnode.ko
./build.ROCKNIX-H700.aarch64/install_pkg/linux-6.18.4/usr/lib/kernel-overlays/base/lib/modules/6.18.4/modules.builtin:kernel/drivers/media v4l2-core/v4l2-mem2mem.ko
./build.ROCKNIX-H700.aarch64/install_pkg/linux-6.18.4/usr/lib/kernel-overlays/base/lib/modules/6.18.4/modules.builtin:kernel/drivers/media v4l2-core/v4l2-dv-timings.ko
./build.ROCKNIX-H700.aarch64/install_pkg/linux-6.18.4/usr/lib/kernel-overlays/base/lib/modules/6.18.4/modules.builtin:kernel/drivers/media v4l2-core/videodev.ko
./build.ROCKNIX-H700.aarch64/install_pkg/linux-6.18.4/usr/lib/kernel-overlays/base/lib/modules/6.18.4/modules.builtin:kernel/drivers/media/common/videobuf2/videobuf2-v4l2.ko
...
./build.ROCKNIX-H700.aarch64/build/retroarch-baee906ef35b99283f9a1a060a2ce5ac86159b63/camera/drivers/video4linux2.c:      RARCH_ERR("[V4L2]: VIDIOC_QBUF\n");
./build.ROCKNIX-H700.aarch64/build/retroarch-baee906ef35b99283f9a1a060a2ce5ac86159b63/camera/drivers/video4linux2.c:camera_driver_t camera v4l2 = {
./build.ROCKNIX-H700.aarch64/build/retroarch-baee906ef35b99283f9a1a060a2ce5ac86159b63/camera/drivers/ffmpeg.c:#define FFMPEG_CAMERA_DEFAULT_BACKEND "v4l2"
./build.ROCKNIX-H700.aarch64/build/retroarch-baee906ef35b99283f9a1a060a2ce5ac86159b63/camera/camera_driver.h:extern camera_driver_t camera v4l2;
./build.ROCKNIX-H700.aarch64/build/retroarch-baee906ef35b99283f9a1a060a2ce5ac86159b63/qb/config.libs.sh:check_val '' V4L2 -lv4l2 '' libv4l  '' '' false
./build.ROCKNIX-H700.aarch64/build/retroarch-baee906ef35b99283f9a1a060a2ce5ac86159b63/qb/config.libs.sh:check_enabled V4L2 VIDEOPROCESSOR 'video processor' 'Video4linux2 is' true
./build.ROCKNIX-H700.aarch64/build/retroarch-baee906ef35b99283f9a1a060a2ce5ac86159b63/qb/config.params.sh:HAVE_V4L2=auto             # Video4linux2 support
```

```sh
grep: build.ROCKNIX-H700.aarch64/build/systemd-255.8/test/testdata: warning: recursive directory loop
grep: build.ROCKNIX-H700.aarch64/build/joyutils-b6703ebf04c839fc47f9e490b68c4d5d885f32f9/linux: warning: recursive directory loop
```

ask llm:

i edited `/mnt/rocknix/distribution/projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf` but after building i cannot find the edited values in `cat /mnt/rocknix/distribution/build.ROCKNIX-H700.aarch64/build/linux-6.18.4/.config`. i searched for a known flag and found the following `.conf` files:

```sh
dennisppaul@dennisppaul:/mnt/rocknix/distribution$ grep -iUR "CONFIG_USB_AUDIO"
projects/Samsung/linux/linux.arm.conf:# CONFIG_USB_AUDIO is not set
projects/Allwinner/linux/linux.arm.conf:# CONFIG_USB_AUDIO is not set
projects/Allwinner/linux/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/Rockchip/devices/RK3288/linux/default/linux.arm.conf:# CONFIG_USB_AUDIO is not set
projects/Rockchip/devices/RK3399/linux/default/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/Rockchip/devices/RK3328/linux/default/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/ROCKNIX/devices/SM8250/linux/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/ROCKNIX/devices/RK3399/linux/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/ROCKNIX/devices/RK3326/linux/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/ROCKNIX/devices/RK3566/linux/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/ROCKNIX/devices/SDM845/linux/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/ROCKNIX/devices/SM8550/linux/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/ROCKNIX/devices/SM8650/linux/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf.bak:# CONFIG_USB_AUDIO is not set
projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf:CONFIG_USB_AUDIO=y
projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf:CONFIG_USB_AUDIO_MIDI=y
projects/ROCKNIX/devices/RK3588/linux/linux.aarch64.conf:CONFIG_USB_AUDIO=m
projects/ROCKNIX/devices/S922X/linux/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/Amlogic/linux/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/NXP/devices/iMX6/linux/linux.arm.conf:CONFIG_USB_AUDIO=m
projects/NXP/devices/iMX8/linux/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
projects/Qualcomm/devices/Dragonboard/linux/linux.aarch64.conf:# CONFIG_USB_AUDIO is not set
...
build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/arm/configs/imx_v6_v7_defconfig:CONFIG_USB_AUDIO=m
build.ROCKNIX-H700.arm/build/linux-6.18.4/drivers/usb/gadget/legacy/Makefile:obj-$(CONFIG_USB_AUDIO)		+= g_audio.o
build.ROCKNIX-H700.aarch64/install_pkg/linux-6.18.4/.image/.config:CONFIG_USB_AUDIO=y
build.ROCKNIX-H700.aarch64/build/linux-6.18.4/include/config/auto.conf:CONFIG_USB_AUDIO=y
build.ROCKNIX-H700.aarch64/build/linux-6.18.4/include/generated/autoconf.h:#define CONFIG_USB_AUDIO 1
build.ROCKNIX-H700.aarch64/build/linux-6.18.4/include/generated/rustc_cfg:--cfg=CONFIG_USB_AUDIO
build.ROCKNIX-H700.aarch64/build/linux-6.18.4/include/generated/rustc_cfg:--cfg=CONFIG_USB_AUDIO="y"
build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/arm/configs/imx_v6_v7_defconfig:CONFIG_USB_AUDIO=m
build.ROCKNIX-H700.aarch64/build/linux-6.18.4/.config.old:CONFIG_USB_AUDIO=y
build.ROCKNIX-H700.aarch64/build/linux-6.18.4/.config.old:CONFIG_USB_AUDIO_MIDI=y
build.ROCKNIX-H700.aarch64/build/linux-6.18.4/kernel/config_data:CONFIG_USB_AUDIO=y
build.ROCKNIX-H700.aarch64/build/linux-6.18.4/drivers/usb/gadget/legacy/Makefile:obj-$(CONFIG_USB_AUDIO)		+= g_audio.o
build.ROCKNIX-H700.aarch64/build/linux-6.18.4/.config:CONFIG_USB_AUDIO=
```

but also this

```sh
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/arm64/configs/defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/arm64/configs/defconfig.orig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/arm/configs/imx_v6_v7_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/arm/configs/pxa_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/arm/configs/davinci_all_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/arm/configs/at91_dt_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/arm/configs/sama5_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/arm/configs/exynos_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/arm/configs/tegra_defconfig:CONFIG_USB_VIDEO_CLASS=y
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/arm/configs/multi_v7_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/mips/configs/loongson3_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/mips/configs/loongson2k_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/arch/loongarch/configs/loongson3_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/.config.old:CONFIG_USB_VIDEO_CLASS=y
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/.config.old:CONFIG_USB_VIDEO_CLASS_INPUT_EVDEV=y
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/drivers/media/usb/Makefile:obj-$(CONFIG_USB_VIDEO_CLASS) += uvc/
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/drivers/media/usb/uvc/Makefile:obj-$(CONFIG_USB_VIDEO_CLASS) += uvcvideo.o
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/drivers/media/usb/uvc/uvc_status.c:#ifdef CONFIG_USB_VIDEO_CLASS_INPUT_EVDEV
./build.ROCKNIX-H700.aarch64/build/linux-6.18.4/drivers/media/usb/uvc/uvc_status.c:#endif /* CONFIG_USB_VIDEO_CLASS_INPUT_EVDEV */
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/arm64/configs/defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/arm64/configs/defconfig.orig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/arm/configs/imx_v6_v7_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/arm/configs/pxa_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/arm/configs/davinci_all_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/arm/configs/at91_dt_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/arm/configs/sama5_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/arm/configs/exynos_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/arm/configs/tegra_defconfig:CONFIG_USB_VIDEO_CLASS=y
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/arm/configs/multi_v7_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/mips/configs/loongson3_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/mips/configs/loongson2k_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.arm/build/linux-6.18.4/arch/loongarch/configs/loongson3_defconfig:CONFIG_USB_VIDEO_CLASS=m
./build.ROCKNIX-H700.arm/build/linux-6.18.4/drivers/media/usb/Makefile:obj-$(CONFIG_USB_VIDEO_CLASS) += uvc/
./build.ROCKNIX-H700.arm/build/linux-6.18.4/drivers/media/usb/uvc/Makefile:obj-$(CONFIG_USB_VIDEO_CLASS) += uvcvideo.o
./build.ROCKNIX-H700.arm/build/linux-6.18.4/drivers/media/usb/uvc/uvc_status.c:#ifdef CONFIG_USB_VIDEO_CLASS_INPUT_EVDEV
./build.ROCKNIX-H700.arm/build/linux-6.18.4/drivers/media/usb/uvc/uvc_status.c:#endif /* CONFIG_USB_VIDEO_CLASS_INPUT_EVDEV */
...
```

should i also or just edit the Allwinner config?


## redundant?!?

 [ ] @umfeld @handheld ( add to [Create Custom ROCKNIX Image](https://codeberg.org/Umfeld/umfeld/src/branch/main/documentation/small-devices/ROCKNIX-Create-Custom-ROCKNIX-Image.md) ):
    - to add camera support modify `/mnt/rocknix/distribution/projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf` ( e.g for *Anbernic R40XXV* ) ( line numbers might vary slightly )
    ```sh
    5267 # CONFIG_USB_PRINTER is not set
    5268 CONFIG_USB_WDM=m
    5269 # CONFIG_USB_TMC is not set
    +
    +#
    +# USB Video Class support (UVC webcams)
    +#
    +CONFIG_USB_VIDEO_CLASS=y
    +CONFIG_USB_VIDEO_CLASS_INPUT_EVDEV=y
    ```
    +
    ```sh
    3960 CONFIG_VIDEOBUF2_DMA_CONTIG=y
    + CONFIG_VIDEOBUF2_VMALLOC=y
    ```
    +
    ```sh
    5432 # CONFIG_USB_AUDIO is not set
    + CONFIG_USB_AUDIO=y
    + CONFIG_USB_AUDIO_MIDI=y
    ```

1. enables **USB webcams (UVC)**
2. enables **USB MIDI / USB audio**

```sh
*** linux.aarch64.conf.orig   2026-01-25 00:00:00.000000000 +0000
--- linux.aarch64.conf        2026-01-25 00:00:00.000000000 +0000
@@ -3790,6 +3790,10 @@
 #
 # Media device types
 #
 CONFIG_MEDIA_CAMERA_SUPPORT=y
+CONFIG_VIDEO_DEV=y
+CONFIG_VIDEO_V4L2=y
+CONFIG_VIDEOBUF2_CORE=y
+CONFIG_VIDEOBUF2_VMALLOC=y
@@ -5432,6 +5436,10 @@
-# CONFIG_USB_AUDIO is not set
+CONFIG_USB_AUDIO=y
+CONFIG_USB_AUDIO_MIDI=y
+CONFIG_USB_VIDEO_CLASS=m
+CONFIG_USB_VIDEO_CLASS_INPUT_EVDEV=m
```

1. Webcam / UVC
    ```sh
    CONFIG_USB_VIDEO_CLASS=y
    CONFIG_USB_VIDEO_CLASS_INPUT_EVDEV=y
    CONFIG_VIDEOBUF2_VMALLOC=y
    ```
    - `m` = module; `y` = built-in
    - VMALLOC support is necessary for memory buffers in some USB webcams
2. USB MIDI / Audio
    ```sh
    CONFIG_USB_AUDIO=y
    CONFIG_USB_AUDIO_MIDI=y
    ```
    - guarantees that all USB audio and MIDI devices are immediately supported
    - already have CONFIG_SND_USB_AUDIO=y, CONFIG_SND_RAWMIDI=y, CONFIG_SND_SEQ_MIDI=y.
==check `build.ROCKNIX-H700.aarch64/build/linux-6.18.4/.config` afterward build for flags==
