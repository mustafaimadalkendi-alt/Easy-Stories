# RELEASE NOTES

## Umfeld v2.7.0 (2026-03-10)

- add Linux box to build test. we now have three build test running on every commit:
    - macOS ( arm64 )
    - Raspberry Pi OS ( aarch64 )
    - Ubuntu 22.4 ( x86_64 )
- add keycodes ( e.g `ENTER`, `TAB`, `BACKSPACE` and F keys )
- `get_files()` now returns just filenames ( not the full path )
- apply fix to prevent CPU burns at low framerates( thx [@schneigelberger](https://codeberg.org/schneigelberger) )
- improve performance of reading pixels back from GPU
- improve `CaptureSDL` performance ( now discards buffered frames )
- vendor portmidi and glm libraries ( for better compatibility with ROCKNIX and other small systems )
- replaced rtmidi with portmidi
- add *instance cloud* + *point cloud* to render A LOT of shapes at high speed
- add shader state stack
- add `debug_begin + debug_print + debug_end`
- add option to always interpret textured shapes as transparent `interpret_textured_shapes_as_transparent`
- `println` etcetera can now print glm vectors
- add option to configure font atlas in `PFont` via `loadFont(file, size, character_atlas)` ( i.e the characters that are available. this allows e.g to add *Umlaute* )
- add `get_ticks()`
- add a few shaders for your pleasure ( e.g blur, dither )
- fix background bug where color range is not interpreted properly

with this release not we are switching *past tense* to *present tense* ( <- still don t like it but that s what *they* mostly do in the git world … hmmm )

## Umfeld v2.6.5 (2026-02-05)

- added `setFrameRate(float)`
- improved gamepad ( e.g added rumble )
- added automated build tests for macOS and RPI
- print available video and render drivers at startup
- added `PeriodicTimer`
- added `pushStyle()` + `popStyle()` ( WIP )
- added `curveVertex()` ( WIP, mix with `vertex()` behaves strange )
- started documentation thread for *small devices* ( incl handhelds )
- added hint to fix gamepad on some handhelds with `hint(ENABLE_HANDHELD_GAMEPAD_FIX)`
- audio subsystems handle *weird* sample rates and audioblock sizes more gracefully
- OpenGL ES renderer can now also handle window resize
- @library added Ableton Link support 
- linux systems can now pin a thread to a specific core with `pin_thread_to_core(int core_id)` which might improve e.g audio performance
- `Sampler` can `replay()` a sample ( rewind + play ) and set a buffer from `std::vector`
- greatly improved build system to exclude almost all external libraries ( helpful for thin system e.g PlayStation Portable (PSP) )
- logging functions ( e.g `console()`, `warning()`, `error()` ) can now be redirected to file with `set_error_output_function(...)`, `set_warning_output_function(...)`, and `set_console_output_function(...)`
- in `PGraphics` reduced pre-allocated vertex buffer size and thined initialization sequence to help devices with smaller memory
- renamed `PGraphicsDefault2D` to `PGraphicsSDL2D`
- `PGraphicsSDL2D` now renders basic shapes with transforms ( basic texture support but no 3D yet )
- `PFont` now uses power-of-two (POT) texture to comply with older systems ( e.g pre OpenGL 2.0 or PSP )
- improved stability with more `nullptr` checks
- OpenGL headers are now exposed
- added option to controll subsystem initialization order with `umfeld::initialize_client_side_subsystems_deferred`
- added an alternative capture implementation based on SDL `SDLCapture` ( `Capture` is based on FFmpeg )
- fixed and improved color conversion functions 
- improved pixel operations ( download from GPU is still VERY slow )
- `loadShader` is more robust now
- add bayer dither shader `ShaderSourceBayerDither` ( with example )
- changed shader uniforms to comply to `a_` naming convention

## Umfeld v2.6.4 (2025-11-27)

- installer script now accepts arguments for release versions and branches ( `--latest`, `--tag` or `--branch` )
- installer script on website now installs latest *release* ( not current latest *commit* ) 
- `OSC` now uses callback idiom `void oscEvent(const OscMessage& message) { ... }`
- fixed `GL_FRAMEBUFFER_SRGB` error in OpenGL ES
- fixed a LOT OF typos ( thank you [@FermeLeLundi](https://codeberg.org/FermeLeLundi) )

## v2.6.3 (2025-11-08)

- fixed installer scripts

## v2.6.2 (2025-11-02)

- on macOS *Umfeld* can now be installed with [Homebrew](https://brew.sh) ( see [umfeld-examples/Advanced/homebrew](https://codeberg.org/Umfeld/umfeld-examples/src/branch/main/Advanced/homebrew) ).

## v2.6.1 (2025-11-02)

- hotfix: repaired broken color conversion in PImage

## v2.6.0 (2025-11-01)

- moved entire [Umfeld project](https://codeberg.org/Umfeld) to [codeberg.org](https://codeberg.org) ( away from GitHub 👋 )
- `audioEvent()` is now removed and fully replaced by `audioEvent(PAudio*)` ( ⚠️ breaking change ⚠️ )
- legacy audio properties are now removed ( ⚠️ breaking change ⚠️ )
- audio devices can now have different audio acquisition mode `AUDIO_BLOCK`, `AUDIO_PER_SAMPLE_NO_INPUT` or `AUDIO_PER_SAMPLE_WITH_INPUT`. the mode can be set with `audio_sample_acquisition_mode`.
    - callback for `AUDIO_BLOCK` is `void audioEvent(const PAudio& audio)`
    - callback for `AUDIO_PER_SAMPLE_NO_INPUT` is `audioEvent(float& left, float& right)`
    - callback for `AUDIO_PER_SAMPLE_WITH_INPUT` is `void audioEvent(float& input_left, float& input_right, float& output_left, float& output_right)`
- fixed PDF and OBJ exporter ( there are still )
- `text()` now ignores stroke state ( i.e no need to call `noStroke()` anymore before rendering text )
- color type is now called `color_t` ( which is a 32-bit unsigned integer aka `uint32_t` )
- color-related functions ( i.e `color(...)`, `stroke(...)`, `fill(...)` and `background(...)` ) are now more *stable* and also accept `color_t` e.g:
    ```c
    color_t c = color(255, 0, 0);
    fill(c);
    ```
- `colorMode()` is now fully implemented
- default color mode is now `colorMode(RGB, 255.0, 255.0, 255.0, 255.0)` ( used to be `colorMode(RGB, 1.0, 1.0, 1.0, 1.0)` ) ( ⚠️ breaking change ⚠️ )
- `color()` function can now also be used outside of `setup()` and `draw()` and uses default color mode ( i.e `colorMode(RGB, 255.0, 255.0, 255.0, 255.0)` ) 
- `setup` and event functions ( e.g `mousePressed` ) can now handle draw commands
- fixed issue where `setup()` was omitted when graphics were disabled
- different string types can now be compared with `equals(a, b)`
- fixed BAUD rate bug in `Serial`
- `UP`, `DOWN`, `LEFT` and `RIGHT` now work with `keyCode`
- `PFont` can now be loaded from URLs as well
- sketch path ( i.e path to `data` folder ) can now be set with `set_sketch_path(path)`
- fixed filled `arc()` drawing
- `Sample` now has a `is_done()` method

## v2.5.0 (2025-10-13)

- added per sample `audioEvent` ( enable with `enable_audio_per_sample_processing = true;` )
- window resize now works ( including pixel density changes )
- fixed reverb
- sampler can now resample data to other sample rates
- color functions now exist in float ( e.g `stroke(0.5)` ) and 8-bit versions ( e.g `stroke_8(127)` ). the 8-bit versions are suffixed with a `_8`.
- fixed library registration

## v2.4.2 (2025-09-22)

- `update` can run in own thread now with `run_update_in_thread = true`
- fixed *Windows UCRT64* installer

## v2.4.0 (2025-09-10)

- translated examples from Processing ( thank you [haram choi @oudeis01](https://github.com/oudeis01) )
- major ( under the hood ) rework of the OpenGL renderer. a few core points are:
    - renderer is now MUCH faster than before ( faster than Processing in some cases )
    - has two different strategies: render shapes by *order of submission* and by *depth-order*
    - can handle transparency properly ( depth sorting )
    - optimized rendering for shapes without or with similar textures 
- `size()` can now handle `P2D` and `P3D` options
- added optional profiler ( see [tracy](https://github.com/wolfpld/tracy) )
- `umfeld-arduino` has matured a LOT. it works now with `arduino-cli` and *Arduino IDE* and surprisingly, it even works on Windows (UCRT64)
- callback functions ( e.g `settings()`, `setup()`, `draw()`, … ) can now be configured with `umfeld_set_callbacks()` and `#define UMFELD_SET_DEFAULT_CALLBACK FALSE`

## v2.3.0 (2025-07-24)

- textures now have filtering and wrapping options with `texture_filter` and `texture_wrap`
- application now set automatically window title to project title
- added option `flip_y_texcoords` to `PImage` to flip y-axis when drawn ( addressing the bottom-left vs bottom-right dilemma )
- terminal renderer has been improved, can draw images now, handles colors, and has been added officially
- pixel operations `loadPixels()`, `pixels[]`, and `updatePixel()` now work
- improved install scripts
- Arch Linux now works again and is detected by installation script
- improved random functions; mode can be set with `set_random_mode()`
- added additional console and warning function that only emit a message once: `console_once()` and `warning_in_function_once()`
- default window name is now deduced from CMake script
- made package and library finding in CMake script more robust 
- improved terminal ( CLI ) renderer
- fixed threaded audio

## v2.2.0 (2025-06-27)

- `size()` can now interpret `DISPLAY_WIDTH, DISPLAY_HEIGHT` to set window to full display width and height
- audio devices can now run in their own thread ( e.g by setting `audio_threaded = true;` in `settings()` )
- shapes can now be exported as PDF or OBJ
- lights are now working
- window location and window title can now be set by application
- `loadBytes()`, `loadStrings()`, and `loadImage()` now support loading from local files as well as URLs and URIs (with base64 + percent + html encoding)
- added `data` folder concept. folder will be automatically copied upon building
- `load...` functions now look for files in `data` folder #breakingchange
- fixed vertex buffer on Windows and Linux
- added dedicated point and line shaders
- added a CLI-based renderer ( WIP )
- added `noLoop()` and `redraw()`
- updated documentation
- improved build scripts. *Umfeld* can now be installed via scripts from repository ( see [Quickstart](README.md#Quickstart) ) .

... and many more bug fixes and minor improvements.

## v2.1.0 (2025-05-24)

- *Umfeld* now runs on macOS, Linux ( including RPI ), and Windows ( still a lot of glitches )
- OpenGL ES 3.0 now works ( as a subset of OpenGL 3.3 core ) ( + on macOS ( M3 ) ANGLE (Almost Native Graphics Layer Engine) works now to develop OpenGL ES )
- KMSDRM now works on RPIs ( i.e running applications without desktop environment )
- added support for gamepad
- replaced GLEW with GLAD ( OpenGL function loading library, prerequisite for OpenGL ES 3.0 )
- added support for serial communinication with `Serial`
- updated RPI image at http://dm-hb.de/umfeld-rpi
- added a *lighter* RPI image without GUI ( i.e X11 or wayland ) at http://dm-hb.de/umfeld-rpi-lite
- updated documentation

## v2.0.1 (2025-04-10)

renamed project to *Umfeld*.

## v2.0.0 (2025-04-04)

this is the first official release of the totally rewritten library now based on [SDL3](https://wiki.libsdl.org/SDL3) with different graphic and audio backends and a flexible subsystem and library structure.
