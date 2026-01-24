# Quality of Life (QoL): Running Application Remotely

applications can be executed from the host via `ssh`. this can also execute an application with a few extra options:

```sh
ssh -t root@$HANDHELD_IP "
export XDG_RUNTIME_DIR=/run/0-runtime-dir
export WAYLAND_DISPLAY=wayland-1
export SDL_VIDEODRIVER=wayland
export SDL_AUDIODRIVER=pulse
$PATH_TO_APPLICATION
"
```

> [!NOTE]
> set environment variables accordingly. for example
> 
> ```sh
> export HANDHELD_IP=192.168.178.169
> export PATH_TO_APPLICATION=/roms/ports/umfeld-application
> ```

alternatively, the more common way to run an application is to `ssh` into the small device and then running the application locally:

```sh
export HANDHELD_IP=192.168.178.15 # device IP can be found in Settings > Network
ssh root@$HANDHELD_IP # login name may vary
/roms/ports/umfeld-application # location and executable name may vary
```
