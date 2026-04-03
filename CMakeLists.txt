cmake_minimum_required(VERSION 3.20)

project(umfeld-lib VERSION 2.7.0)

message(STATUS "----------------------------------------")
message(STATUS "UMFELD LIBRARY")
message(STATUS "----------------------------------------")

# TODO decide for either `ENABLE_` or `DISABLE_` convention for options

option(DISABLE_SDL3 "Disable SDL3 support" OFF)
option(DISABLE_CURL "Disable curl support" OFF)
option(DISABLE_GRAPHICS "Disable graphics support" OFF)
option(DISABLE_GLM "Disable GLM support" OFF)
option(DISABLE_AUDIO "Disable audio ( SDL3 + portaudio ) support" OFF)
option(DISABLE_VIDEO "Disable video ( ffmpeg ) support" OFF)
option(DISABLE_PDF "Disable PDF export ( cairo )" OFF)
option(ENABLE_PORTAUDIO "Enable PortAudio output" ON)
option(ENABLE_CAPTURE "Enable Capture" ON)
option(ENABLE_ANGLE "Enable ANGLE OpenGL ES emulation on macOS ( apple silicon )" OFF)
option(DISABLE_NCURSES "Disable ncurses support" OFF)
option(DISABLE_OPENGL "Disable OpenGL support" OFF)
option(DISABLE_FONT "Disable font rendering ( harfbuzz + freetype ) support" OFF)
option(DISABLE_MIDI "Disable MIDI support" OFF)
option(DISABLE_SERIAL "Disable Serial/UART support" OFF)
option(DISABLE_NATIVE_FILE_DIALOGS "Disable native file dialogs support" OFF)

option(DISABLE_MAIN "Disable main function" OFF)
option(ENABLE_PEDANTIC_COMPILER "Enable pedantic compiler warnings" OFF)
option(ENABLE_PROFILING "Enable Tracy Profiler" OFF)
option(UMFELD_VENDORED "Build umfeld from source" ON)

# TODO remove SDL3 dependency
if (DISABLE_SDL3)
    message(WARNING "ATM it is not possible to disable SDL3. re-enabling SDL3 support.")
    set(DISABLE_SDL3 OFF CACHE BOOL "Disable SDL3 support" FORCE)
endif ()

##########################################################################################################
### PLATFORM FIXES                                                                                      ###
##########################################################################################################

# suppress ranlib "has no symbols" warnings for empty object files (conditionally-compiled backends)
if (APPLE)
    set(CMAKE_C_ARCHIVE_CREATE "<CMAKE_AR> Scr <TARGET> <LINK_FLAGS> <OBJECTS>")
    set(CMAKE_CXX_ARCHIVE_CREATE "<CMAKE_AR> Scr <TARGET> <LINK_FLAGS> <OBJECTS>")
    set(CMAKE_C_ARCHIVE_FINISH "<CMAKE_RANLIB> -no_warning_for_no_symbols -c <TARGET>")
    set(CMAKE_CXX_ARCHIVE_FINISH "<CMAKE_RANLIB> -no_warning_for_no_symbols -c <TARGET>")
endif ()

##########################################################################################################
### SHARED HELPER — used by both precompiled and vendored add_umfeld_libs()                            ###
##########################################################################################################

function(_umfeld_setup_target _target)
    set_target_properties(${_target} PROPERTIES POSITION_INDEPENDENT_CODE ON)

    # pffft SIMD detection
    if (EMSCRIPTEN)
        message(STATUS "PROCESSOR     : Emscripten/WASM")
        target_compile_definitions(${_target} PRIVATE PFFFT_SIMD_DISABLE)
    elseif (CMAKE_SYSTEM_PROCESSOR MATCHES "arm" OR CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64")
        message(STATUS "PROCESSOR     : ARM/NEON")
        target_compile_definitions(${_target} PRIVATE PFFFT_SIMD_DISABLE)
    elseif (CMAKE_SYSTEM_PROCESSOR MATCHES "x86|amd64|i686")
        message(STATUS "PROCESSOR     : x86/SSE detected")
        target_compile_definitions(${_target} PRIVATE PFFFT_SIMD_ENABLE)
        if (MSVC)
            target_compile_options(${_target} PRIVATE /arch:SSE2)
        else ()
            target_compile_options(${_target} PRIVATE -msse2 -mfpmath=sse)
        endif ()
    endif ()

    # Copy data folder
    get_target_property(_src_dir ${_target} SOURCE_DIR)
    set(_data_src "${_src_dir}/data")
    set(_data_dst "${CMAKE_CURRENT_BINARY_DIR}/data")
    if (EXISTS "${_data_src}")
        message(STATUS "'data' FOLDER : copying to build directory")
        add_custom_command(
                TARGET ${_target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${_data_src}" "${_data_dst}"
                COMMENT "Copying data folder to output directory"
        )
    else ()
        message(STATUS "'data' FOLDER : not found")
    endif ()

    message(STATUS "----------------------------------------")
endfunction()

##########################################################################################################
### PRECOMPILED / VENDORED MODE                                                                        ###
##########################################################################################################

# --- PRECOMPILED MODE: skip source build, only define add_umfeld_libs() and return ---
if (NOT UMFELD_VENDORED)

    if (NOT DEFINED UMFELD_INSTALL_DIR)
        set(UMFELD_INSTALL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/install"
                CACHE INTERNAL "Umfeld precompiled install prefix")
    endif ()

    if (NOT EXISTS "${UMFELD_INSTALL_DIR}/lib/pkgconfig/umfeld.pc")
        message(WARNING
                "Umfeld precompiled install not found at:\n"
                "  ${UMFELD_INSTALL_DIR}\n\n"
                "Falling back to vendored (from-source) build.\n"
                "To use precompiled mode, build + install once with:\n"
                "  export UMFELD_PATH=${CMAKE_CURRENT_SOURCE_DIR}\n"
                "  cd $UMFELD_PATH\n"
                "  cmake -B build -DCMAKE_INSTALL_PREFIX=$UMFELD_PATH/install\n"
                "  cmake --build build\n"
                "  cmake --install build\n"
        )
        set(UMFELD_VENDORED ON)
    else ()
        message(STATUS "UMFELD MODE   : precompiled (skipping source build)")

        function(add_umfeld_libs)
            find_package(Umfeld REQUIRED PATHS "${UMFELD_INSTALL_DIR}" NO_DEFAULT_PATH)

            if (TARGET Umfeld::umfeld-lib)
                set(_LIB Umfeld::umfeld-lib)
                set(_IFACE Umfeld::umfeld-lib-interface)
            elseif (TARGET umfeld-lib)
                set(_LIB umfeld-lib)
                set(_IFACE umfeld-lib-interface)
            else ()
                message(FATAL_ERROR "No umfeld targets found after find_package(Umfeld).")
            endif ()

            target_link_libraries(${PROJECT_NAME} PRIVATE ${_IFACE})
            target_link_libraries(${PROJECT_NAME} PRIVATE ${_LIB})
            _umfeld_setup_target(${PROJECT_NAME})
        endfunction()

        return()
    endif ()
endif ()

##########################################################################################################
### INTERNAL OPTIONS + VARIABLES                                                                       ###
##########################################################################################################

set(UMFELD_CXX_VERSION "cxx_std_17")
option(USE_ASCII_LOGGING "Disable UTF-8 symbols for log output" OFF)
include(GNUInstallDirs)

##########################################################################################################
### PROPAGATE VERSION                                                                                  ###
##########################################################################################################

configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/include/UmfeldVersion.h.in"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/UmfeldVersion.h"
        @ONLY
)

##########################################################################################################
### LIBRARY FUNCTIONS                                                                                  ###
##########################################################################################################

function(set_compile_definition_macro option definition_text)
    # TODO use this to replace `target_compile_definitions` calls in script
    #      target_compile_definitions(umfeld-lib-interface INTERFACE ...)
    #      target_compile_definitions(umfeld-lib PUBLIC ...)
    target_compile_definitions(umfeld-lib-interface INTERFACE ${option})
    target_compile_definitions(umfeld-lib PUBLIC ${option})
    message(STATUS "${definition_text}${option}")
endfunction()

function(setup_library_search_paths)
    # set up common search paths (call once)
    if (APPLE)
        # Homebrew
        find_program(BREW_FOUND brew)
        if (BREW_FOUND)
            execute_process(
                    COMMAND brew --prefix
                    OUTPUT_VARIABLE HOMEBREW_PREFIX
                    OUTPUT_STRIP_TRAILING_WHITESPACE
            )
            set(HOMEBREW_LIB_PATH "${HOMEBREW_PREFIX}/lib")
            set(HOMEBREW_INCLUDE_PATH "${HOMEBREW_PREFIX}/include")
            set(ENV{PKG_CONFIG_PATH} "${HOMEBREW_LIB_PATH}/pkgconfig:$ENV{PKG_CONFIG_PATH}")
            list(APPEND CMAKE_PREFIX_PATH "${HOMEBREW_PREFIX}")
            message(STATUS "HOMEBREW PRFX : ${HOMEBREW_PREFIX}")
            message(STATUS "HOMEBREW LIBS : ${HOMEBREW_LIB_PATH}")
            message(STATUS "HOMEBREW INCL : ${HOMEBREW_INCLUDE_PATH}")
        else ()
            message(STATUS "HOMEBREW      : not found")
        endif ()

        # MacPorts
        find_program(PORT_FOUND port)
        if (PORT_FOUND)
            execute_process(
                    COMMAND port dir
                    OUTPUT_VARIABLE MACPORTS_PREFIX
                    OUTPUT_STRIP_TRAILING_WHITESPACE
            )
            set(MACPORTS_LIB_PATH "${MACPORTS_PREFIX}/lib")
            set(MACPORTS_INCLUDE_PATH "${MACPORTS_PREFIX}/include")
            set(ENV{PKG_CONFIG_PATH} "${MACPORTS_LIB_PATH}/pkgconfig:$ENV{PKG_CONFIG_PATH}")
            list(APPEND CMAKE_PREFIX_PATH "${MACPORTS_PREFIX}")
            message(STATUS "MACPORTS PRFX : ${MACPORTS_PREFIX}")
            message(STATUS "MACPORTS LIBS : ${MACPORTS_LIB_PATH}")
            message(STATUS "MACPORTS INCL : ${MACPORTS_INCLUDE_PATH}")
        else ()
            message(STATUS "MACPORTS      : not found")
        endif ()

        # Warning if neither was found
        if (NOT BREW_FOUND AND NOT PORT_FOUND)
            message(WARNING "Neither HOMEBREW nor MACPORTS found. Build may fail.")
        endif ()

        # Propagate all useful paths
        set(CMAKE_PREFIX_PATH ${CMAKE_PREFIX_PATH} PARENT_SCOPE)
        set(HOMEBREW_PREFIX "${HOMEBREW_PREFIX}" CACHE INTERNAL "")
        set(HOMEBREW_LIB_PATH "${HOMEBREW_LIB_PATH}" CACHE INTERNAL "")
        set(HOMEBREW_INCLUDE_PATH "${HOMEBREW_INCLUDE_PATH}" CACHE INTERNAL "")
        set(MACPORTS_PREFIX "${MACPORTS_PREFIX}" CACHE INTERNAL "")
        set(MACPORTS_LIB_PATH "${MACPORTS_LIB_PATH}" CACHE INTERNAL "")
        set(MACPORTS_INCLUDE_PATH "${MACPORTS_INCLUDE_PATH}" CACHE INTERNAL "")
    endif ()
endfunction()

function(discover_library
        TARGET_NAME
        FIND_PACKAGE_NAME
        FIND_PACKAGE_TARGET
        PKG_CONFIG_NAME
        PKG_CONFIG_VAR
        MANUAL_LIB_NAMES
        MANUAL_HEADER_NAME
        LINK_SCOPE
)
    set(LIB_FOUND FALSE)
    set(FOUND_METHOD "")
    set(USING_DESC "")

    if (USE_ASCII_LOGGING)
        set(SYMBOL_OK "[OK]  ")
        set(SYMBOL_FAIL "[FAIL]")
    else ()
        set(SYMBOL_OK "✓")
        set(SYMBOL_FAIL "✗")
    endif ()

    find_package(${FIND_PACKAGE_NAME} QUIET)

    if (${FIND_PACKAGE_NAME}_FOUND)
        if (TARGET ${FIND_PACKAGE_TARGET})
            # validate imported target include directories
            set(_TARGET_INCLUDE_DIRS_VALID TRUE)
            get_target_property(_TARGET_INC_DIRS ${FIND_PACKAGE_TARGET} INTERFACE_INCLUDE_DIRECTORIES)
            if (_TARGET_INC_DIRS)
                foreach (_INC_DIR IN LISTS _TARGET_INC_DIRS)
                    # Skip generator expressions, they are evaluated later
                    string(FIND "${_INC_DIR}" "$<" _GEN_EXPR_POS)
                    if (_GEN_EXPR_POS EQUAL -1)
                        if (NOT EXISTS "${_INC_DIR}")
                            set(_TARGET_INCLUDE_DIRS_VALID FALSE)
                            #                            message(STATUS "    WARNING: ${FIND_PACKAGE_TARGET} has invalid include path: ${_INC_DIR}")
                            break()
                        endif ()
                    endif ()
                endforeach ()
            endif ()

            if (_TARGET_INCLUDE_DIRS_VALID)
                target_link_libraries(${TARGET_NAME} ${LINK_SCOPE} ${FIND_PACKAGE_TARGET})
                set(LIB_FOUND TRUE)
                set(FOUND_METHOD "'find_package'")
                set(USING_DESC "target")
            endif ()
        else ()
            string(TOUPPER ${FIND_PACKAGE_NAME} UPPER_NAME)
            if (DEFINED ${UPPER_NAME}_LIBRARIES)
                target_link_libraries(${TARGET_NAME} ${LINK_SCOPE} ${${UPPER_NAME}_LIBRARIES})
                if (DEFINED ${UPPER_NAME}_INCLUDE_DIRS)
                    target_include_directories(${TARGET_NAME} ${LINK_SCOPE} ${${UPPER_NAME}_INCLUDE_DIRS})
                endif ()
                set(LIB_FOUND TRUE)
                set(FOUND_METHOD "'find_package'")
                set(USING_DESC "variables")
            endif ()
        endif ()
    endif ()

    if (NOT LIB_FOUND)
        find_package(PkgConfig QUIET)
        if (PKG_CONFIG_FOUND)
            pkg_check_modules(${PKG_CONFIG_VAR} QUIET IMPORTED_TARGET ${PKG_CONFIG_NAME})
            if (${PKG_CONFIG_VAR}_FOUND)
                target_link_libraries(${TARGET_NAME} ${LINK_SCOPE} PkgConfig::${PKG_CONFIG_VAR})
                set(LIB_FOUND TRUE)
                set(FOUND_METHOD "'pkg-config'  ")
                set(USING_DESC "variables")
            endif ()
        endif ()
    endif ()

    if (NOT LIB_FOUND)
        if (APPLE)
            set(_FALLBACK_PATHS)
            if (DEFINED HOMEBREW_PREFIX)
                list(APPEND _FALLBACK_PATHS "${HOMEBREW_PREFIX}")
            endif ()
            if (DEFINED MACPORTS_PREFIX)
                list(APPEND _FALLBACK_PATHS "${MACPORTS_PREFIX}")
            endif ()
            list(APPEND _FALLBACK_PATHS "/usr/local")

            foreach (PREFIX IN LISTS _FALLBACK_PATHS)
                if (EXISTS "${PREFIX}/lib")
                    target_link_directories(${TARGET_NAME} ${LINK_SCOPE} "${PREFIX}/lib")
                endif ()
                if (EXISTS "${PREFIX}/include")
                    target_include_directories(${TARGET_NAME} ${LINK_SCOPE} "${PREFIX}/include")
                endif ()
            endforeach ()
        endif ()

        find_library(${PKG_CONFIG_VAR}_LIBRARY NAMES ${MANUAL_LIB_NAMES})
        find_path(${PKG_CONFIG_VAR}_INCLUDE_DIR ${MANUAL_HEADER_NAME})

        if (${PKG_CONFIG_VAR}_LIBRARY AND ${PKG_CONFIG_VAR}_INCLUDE_DIR)
            target_link_libraries(${TARGET_NAME} ${LINK_SCOPE} ${${PKG_CONFIG_VAR}_LIBRARY})
            target_include_directories(${TARGET_NAME} ${LINK_SCOPE} ${${PKG_CONFIG_VAR}_INCLUDE_DIR})
            set(LIB_FOUND TRUE)
            set(FOUND_METHOD "manual        ")
            set(USING_DESC "variables")
        endif ()
    endif ()

    set(${FIND_PACKAGE_NAME}_FOUND ${LIB_FOUND} PARENT_SCOPE)

    # -- Final printout --
    string(LENGTH "${FIND_PACKAGE_NAME}" name_len)
    math(EXPR pad_len "18 - ${name_len}")
    string(REPEAT " " ${pad_len} pad)

    if (LIB_FOUND)
        message(STATUS "    PACKAGE: ${FIND_PACKAGE_NAME}${pad}${SYMBOL_OK} found with ${FOUND_METHOD} ( ${USING_DESC} )")
    else ()
        message(STATUS "[PACKAGE]: ${FIND_PACKAGE_NAME}${pad}${SYMBOL_FAIL} not found")
        message(FATAL_ERROR "${FIND_PACKAGE_NAME} not found! Please install ${FIND_PACKAGE_NAME} development files.")
    endif ()
endfunction(discover_library)

setup_library_search_paths()

##########################################################################################################
### ADD SOURCE + HEADER FILES                                                                          ###
##########################################################################################################

set(_UMF_BASE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)

# common (platform-agnostic) patterns

set(_UMF_PATTERNS
        ${_UMF_BASE_DIR}/*.cpp
        ${_UMF_BASE_DIR}/libraries/*.cpp
        ${_UMF_BASE_DIR}/libraries/libtess2/*.c
        ${_UMF_BASE_DIR}/libraries/clipper/*.cpp
        ${_UMF_BASE_DIR}/libraries/ip/*.cpp
        ${_UMF_BASE_DIR}/libraries/osc/*.cpp
        ${_UMF_BASE_DIR}/libraries/pffft/*.c
)

if (NOT DISABLE_NATIVE_FILE_DIALOGS)
    list(APPEND _UMF_PATTERNS "${_UMF_BASE_DIR}/libraries/tinyfiledialogs.c")
endif (NOT DISABLE_NATIVE_FILE_DIALOGS)

# platform-specific additions

if (APPLE)
    list(APPEND _UMF_PATTERNS
            ${_UMF_BASE_DIR}/libraries/ip/posix/*.cpp
    )
    if (ENABLE_CAPTURE)
        list(APPEND _UMF_PATTERNS
                ${_UMF_BASE_DIR}/Capture.mm
        )
    endif (ENABLE_CAPTURE)
elseif (WIN32)
    list(APPEND _UMF_PATTERNS
            ${_UMF_BASE_DIR}/libraries/ip/win32/*.cpp
    )
else () # other UNIX-ish platforms default to posix
    list(APPEND _UMF_PATTERNS
            ${_UMF_BASE_DIR}/libraries/ip/posix/*.cpp
    )
endif ()

file(GLOB UMFELD_SOURCE_FILES CONFIGURE_DEPENDS ${_UMF_PATTERNS})

if (NOT TARGET umfeld-lib-interface)
    add_library(umfeld-lib-interface INTERFACE)
    target_compile_features(umfeld-lib-interface INTERFACE ${UMFELD_CXX_VERSION})
    target_include_directories(umfeld-lib-interface INTERFACE
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/shaders>
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/libraries>
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/libraries/dr_libs>
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/libraries/ip>
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/libraries/libtess2>
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/libraries/osc>
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/libraries/pffft>
            $<INSTALL_INTERFACE:include>
            $<INSTALL_INTERFACE:include/shaders>
            $<INSTALL_INTERFACE:include/libraries>
            $<INSTALL_INTERFACE:include/libraries/dr_libs>
            $<INSTALL_INTERFACE:include/libraries/ip>
            $<INSTALL_INTERFACE:include/libraries/libtess2>
            $<INSTALL_INTERFACE:include/libraries/osc>
            $<INSTALL_INTERFACE:include/libraries/pffft>
    )
endif ()

if (NOT TARGET umfeld-lib)
    add_library(umfeld-lib ${UMFELD_SOURCE_FILES})
    target_compile_features(umfeld-lib PUBLIC ${UMFELD_CXX_VERSION})
    if (NOT DISABLE_OPENGL AND NOT EMSCRIPTEN)
        target_link_libraries(umfeld-lib
                PUBLIC umfeld-lib-interface # ← gives umfeld-lib the include/ path
                PRIVATE glad                # ← keep glad private
        )
    else ()
        target_link_libraries(umfeld-lib
                PUBLIC umfeld-lib-interface # ← gives umfeld-lib the include/ path
        )
    endif ()
endif ()

if (BUILD_STANDALONE)
    add_executable(umfeld-main ${UMFELD_SOURCE_FILES})
    target_compile_definitions(umfeld-main PUBLIC UMFELD_STANDALONE)
    target_compile_features(umfeld-main PUBLIC ${UMFELD_CXX_VERSION})
    target_link_libraries(umfeld-main PRIVATE umfeld-lib umfeld-lib-interface)
    # else ()
    #     if (NOT TARGET umfeld-lib)
    #         add_library(umfeld-lib ${UMFELD_SOURCE_FILES})
    #         target_compile_features(umfeld-lib PUBLIC ${UMFELD_CXX_VERSION})
    #         target_include_directories(umfeld-lib-interface
    #           INTERFACE
    #             $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    #             $<INSTALL_INTERFACE:include>
    #         )
    #     endif ()
endif ()

# specify include directories incl vendored libraries

# target_include_directories(umfeld-lib PUBLIC
#         ${CMAKE_CURRENT_SOURCE_DIR}/include
#         ${CMAKE_CURRENT_SOURCE_DIR}/include/shaders
#         ${CMAKE_CURRENT_SOURCE_DIR}/include/libraries
#         ${CMAKE_CURRENT_SOURCE_DIR}/include/libraries/dr_libs
#         ${CMAKE_CURRENT_SOURCE_DIR}/include/libraries/ip
#         ${CMAKE_CURRENT_SOURCE_DIR}/include/libraries/libtess2
#         ${CMAKE_CURRENT_SOURCE_DIR}/include/libraries/osc
#         ${CMAKE_CURRENT_SOURCE_DIR}/include/libraries/pffft
# )

##########################################################################################################
### GLOBAL VARIABLES + EN/DISABLE LIBRARIES/MODULES                                                    ###
##########################################################################################################

# application name

if (NOT DEFINED UMFELD_APP_NAME)
    set(UMFELD_APP_NAME "${CMAKE_PROJECT_NAME}")
endif ()
#target_compile_definitions(umfeld-lib PUBLIC UMFELD_APP_NAME=\"${UMFELD_APP_NAME}\")
#message(STATUS "APP NAME      : ${UMFELD_APP_NAME}")
set_compile_definition_macro(UMFELD_APP_NAME=\"${UMFELD_APP_NAME}\" "APP NAME      : ")

# module options

if (DISABLE_MAIN)
    message(STATUS "DISABLE_MAIN  : no `main` function entry point. must be defined in project.")
else ()
    target_compile_definitions(umfeld-lib PUBLIC SDL_MAIN_USE_CALLBACKS)
endif (DISABLE_MAIN)

if (ENABLE_PEDANTIC_COMPILER)
    message(STATUS "ENABLE_PEDAN… : enable pedantic compiler warnings.")
    target_compile_options(umfeld-lib PRIVATE
            -Wall # enable all warnings
            -Wextra # enable extra warnings
            -Wpedantic # enable pedantic warnings
            #            -Werror # treat warnings as errors
            -Wconversion
            -Wshadow
    )
    target_compile_options(umfeld-lib-interface INTERFACE
            -Wall
            -Wextra
            -Wconversion
            -Wshadow
    )
endif (ENABLE_PEDANTIC_COMPILER)

function(define_option_macro option enable_text)
    if (${option})
        target_compile_definitions(umfeld-lib-interface INTERFACE ${option})
        target_compile_definitions(umfeld-lib PUBLIC ${option})
        message(STATUS "${enable_text}")
    endif ()
endfunction()


##########################################################################################################
### CHECK SYSTEM TYPE                                                                                  ###
##########################################################################################################

# possible options:
#
# - SYSTEM_MACOS
# - SYSTEM_UNIX
#     - SYSTEM_UNIX_RASPBERRY_PI ( + SYSTEM_UNIX )
#     - SYSTEM_UNIX_ROCKNIX ( + SYSTEM_UNIX )
# - SYSTEM_WINDOWS
# - SYSTEM_EMSCRIPTEN
# - SYSTEM_PSP
# - SYSTEM_UNDEFINED

if (EMSCRIPTEN)
    message(STATUS "SYSTEM        : Emscripten (WebAssembly)")
    target_compile_definitions(umfeld-lib-interface INTERFACE SYSTEM_EMSCRIPTEN)
    target_compile_definitions(umfeld-lib PUBLIC SYSTEM_EMSCRIPTEN)
    # Force-disable features unavailable on Emscripten
    set(DISABLE_AUDIO ON CACHE BOOL "" FORCE)
    set(DISABLE_VIDEO ON CACHE BOOL "" FORCE)
    set(DISABLE_PDF ON CACHE BOOL "" FORCE)
    set(DISABLE_NCURSES ON CACHE BOOL "" FORCE)
    set(DISABLE_CURL ON CACHE BOOL "" FORCE)
    set(DISABLE_MIDI ON CACHE BOOL "" FORCE)
    set(DISABLE_SERIAL ON CACHE BOOL "" FORCE)
    set(DISABLE_NATIVE_FILE_DIALOGS ON CACHE BOOL "" FORCE)
    set(ENABLE_PORTAUDIO OFF CACHE BOOL "" FORCE)
    set(ENABLE_CAPTURE OFF CACHE BOOL "" FORCE)
    # freetype and harfbuzz are available as Emscripten ports; do NOT disable font
    # Force OpenGL ES 3.0 (WebGL 2.0)
    set(UMFELD_OPENGL_VERSION "OPENGL_ES_3_0" CACHE STRING "" FORCE)
elseif (APPLE)
    message(STATUS "SYSTEM        : macOS")
    target_compile_definitions(umfeld-lib-interface INTERFACE SYSTEM_MACOS)
    target_compile_definitions(umfeld-lib PUBLIC SYSTEM_MACOS)
elseif (UNIX)
    # default to UNIX
    set(SYSTEM_TYPE "UNIX")
    set(SYSTEM_DEFINE SYSTEM_UNIX)
    # try to detect Raspberry Pi
    if (EXISTS "/proc/device-tree/model")
        file(READ "/proc/device-tree/model" DEVICE_MODEL)
        string(TOLOWER "${DEVICE_MODEL}" DEVICE_MODEL_LOWER)
        if (DEVICE_MODEL_LOWER MATCHES "raspberry")
            set(RASPBERRY_PI TRUE)
        endif ()
    endif ()
    # try to detect ROCKNIX
    # check toolchain file path
    if (CMAKE_TOOLCHAIN_FILE)
        string(TOLOWER "${CMAKE_TOOLCHAIN_FILE}" TOOLCHAIN_FILE_LOWER)
        if (TOOLCHAIN_FILE_LOWER MATCHES "rocknix")
            set(ROCKNIX TRUE)
        endif ()
    endif ()
    # check compiler name (e.g., aarch64-rocknix-linux-gnu-gcc)
    if (NOT ROCKNIX AND CMAKE_C_COMPILER)
        string(TOLOWER "${CMAKE_C_COMPILER}" COMPILER_LOWER)
        if (COMPILER_LOWER MATCHES "rocknix")
            set(ROCKNIX TRUE)
        endif ()
    endif ()
    # check SYSROOT environment variable
    if (NOT ROCKNIX AND DEFINED ENV{SYSROOT})
        string(TOLOWER "$ENV{SYSROOT}" SYSROOT_LOWER)
        if (SYSROOT_LOWER MATCHES "rocknix")
            set(ROCKNIX TRUE)
        endif ()
    endif ()
    # check CMAKE_SYSROOT
    if (NOT ROCKNIX AND CMAKE_SYSROOT)
        string(TOLOWER "${CMAKE_SYSROOT}" CMAKE_SYSROOT_LOWER)
        if (CMAKE_SYSROOT_LOWER MATCHES "rocknix")
            set(ROCKNIX TRUE)
        endif ()
    endif ()
    if (RASPBERRY_PI)
        message(STATUS "SYSTEM        : ${SYSTEM_TYPE} ( on Raspberry Pi )")
        target_compile_definitions(umfeld-lib-interface INTERFACE SYSTEM_UNIX_RASPBERRY_PI)
        target_compile_definitions(umfeld-lib PUBLIC SYSTEM_UNIX_RASPBERRY_PI)
    elseif (ROCKNIX)
        message(STATUS "SYSTEM        : ${SYSTEM_TYPE} ( on ROCKNIX )")
        target_compile_definitions(umfeld-lib-interface INTERFACE SYSTEM_UNIX_ROCKNIX)
        target_compile_definitions(umfeld-lib PUBLIC SYSTEM_UNIX_ROCKNIX)
    else ()
        message(STATUS "SYSTEM        : ${SYSTEM_TYPE}")
    endif ()
    target_compile_definitions(umfeld-lib-interface INTERFACE ${SYSTEM_DEFINE})
    target_compile_definitions(umfeld-lib PUBLIC ${SYSTEM_DEFINE})
elseif (WIN32)
    message(STATUS "SYSTEM        : Windows")
    target_compile_definitions(umfeld-lib-interface INTERFACE SYSTEM_WINDOWS)
    target_compile_definitions(umfeld-lib PUBLIC SYSTEM_WINDOWS)
elseif (PSP)
    message(STATUS "SYSTEM        : PlayStation Portable (PSP)")
    message(WARNING "PSP platform detected, but not very well supported ATM. Good Luck!")
    target_compile_definitions(umfeld-lib-interface INTERFACE SYSTEM_PSP)
    target_compile_definitions(umfeld-lib PUBLIC SYSTEM_PSP)
else ()
    message(STATUS "SYSTEM        : Undefined, Good Luck!")
    target_compile_definitions(umfeld-lib-interface INTERFACE SYSTEM_UNDEFINED)
    target_compile_definitions(umfeld-lib PUBLIC SYSTEM_UNDEFINED)
endif ()

##########################################################################################################
### PROPAGATE OPTION FLAGS AS COMPILE DEFINITIONS                                                      ###
##########################################################################################################

# NOTE these must come AFTER the system-type block above, because the Emscripten
#      section force-sets many DISABLE_* variables that were not yet ON at option() time.

define_option_macro(DISABLE_SDL3 "DISABLING     : SDL3")
define_option_macro(DISABLE_CURL "DISABLING     : curl")
define_option_macro(DISABLE_GRAPHICS "DISABLING     : graphics")
define_option_macro(DISABLE_AUDIO "DISABLING     : audio")
define_option_macro(DISABLE_VIDEO "DISABLING     : video")
define_option_macro(DISABLE_PDF "DISABLING     : pdf")
define_option_macro(ENABLE_PORTAUDIO "ENABLING      : PortAudio Driver")
define_option_macro(ENABLE_CAPTURE "ENABLING      : Capture")
define_option_macro(ENABLE_ANGLE "ENABLING      : ANGLE")
define_option_macro(DISABLE_NCURSES "DISABLING     : ncurses")
define_option_macro(DISABLE_OPENGL "DISABLING     : OpenGL")
define_option_macro(DISABLE_FONT "DISABLING     : font support with harfbuzz + freetype")
define_option_macro(DISABLE_MIDI "DISABLING     : disable MIDI")
define_option_macro(DISABLE_SERIAL "DISABLING     : disable Serial/UART")
define_option_macro(DISABLE_NATIVE_FILE_DIALOGS "DISABLING     : disable tiny file dialogs")

##########################################################################################################
### GPUBridge: zero-copy Vulkan/GL interop (Linux only, auto-detected)                                ###
##########################################################################################################

if (UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
    find_package(Vulkan QUIET)
    if (Vulkan_FOUND)
        message(STATUS "ENABLING      : GPUBridge zero-copy (Vulkan found at ${Vulkan_INCLUDE_DIRS})")
        target_compile_definitions(umfeld-lib-interface INTERFACE ENABLE_ZEROCOPY)
        target_compile_definitions(umfeld-lib PUBLIC ENABLE_ZEROCOPY)
        target_include_directories(umfeld-lib PUBLIC ${Vulkan_INCLUDE_DIRS})
        target_link_libraries(umfeld-lib PUBLIC ${Vulkan_LIBRARIES})
    else ()
        message(STATUS "GPUBridge     : Vulkan not found — zero-copy disabled, CPU PBO fallback active")
    endif ()
endif ()

##########################################################################################################
### OPEN_GL VERSION + GLAD (vendored)                                                                  ###
##########################################################################################################

# possible options:
#
# - OPENGL_3_3_CORE
# - OPENGL_ES_3_0
# - OPENGL_2_0 ( not properly maintained )

if (NOT DISABLE_GRAPHICS)
    if (NOT DISABLE_OPENGL)
        if (RASPBERRY_PI OR ROCKNIX)
            set(UMFELD_DEFAULT_OPENGL_VERSION "OPENGL_ES_3_0" CACHE STRING "OpenGL version used in umfeld")
        else ()
            set(UMFELD_DEFAULT_OPENGL_VERSION "OPENGL_3_3_CORE" CACHE STRING "OpenGL version used in umfeld")
        endif ()
        # NOTE auto-generated files with GLAD 2 ( on macOS ):
        #    brew install glad2
        #    glad --api="gl:core=3.3" --out-path=external/glad_opengl_33 c
        #    glad --api="gl:compatibility=2.0" --out-path=external/glad_opengl_20 c
        #    glad --api="gles2=3.0" --out-path=external/glad_opengles_30 c
        # TODO maybe move this into library folder(s)?
        set(UMFELD_GLAD_BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external" CACHE STRING "GLAD base directory")

        # if OpenGL not set use default
        if (NOT UMFELD_OPENGL_VERSION)
            set(UMFELD_OPENGL_VERSION "${UMFELD_DEFAULT_OPENGL_VERSION}")
            message(STATUS "OPEN_GL(app)  : ${UMFELD_DEFAULT_OPENGL_VERSION} ( UMFELD_OPENGL_VERSION not set, using default )")
        else ()
            message(STATUS "OPEN_GL(app)  : ${UMFELD_OPENGL_VERSION}")
        endif ()

        if (UMFELD_OPENGL_VERSION STREQUAL "OPENGL_3_3_CORE" OR UMFELD_OPENGL_VERSION STREQUAL "3.3")
            set(OPENGL_3_3_CORE TRUE)
        elseif (UMFELD_OPENGL_VERSION STREQUAL "OPENGL_2_0")
            set(OPENGL_2_0 TRUE)
            message(WARNING "OPENGL_2_0 may not be properly supported.")
        elseif (UMFELD_OPENGL_VERSION STREQUAL "OPENGL_ES_3_0" OR UMFELD_OPENGL_VERSION STREQUAL "OPENGL_ES_3_0")
            set(OPENGL_ES_3_0 TRUE)
        elseif (UMFELD_OPENGL_VERSION STREQUAL "OPENGL_ES_2_0")
            set(OPENGL_ES_2_0 TRUE)
        else ()
            message(STATUS "Invalid OPENGL_VERSION: ${UMFELD_OPENGL_VERSION} must be `OPENGL_3_3_CORE`, `OPENGL_2_0`, `OPENGL_ES_3_0`, or `OPENGL_ES_2_0`")
            message(STATUS "using default: ${UMFELD_DEFAULT_OPENGL_VERSION}")
            set(OPENGL_3_3_CORE TRUE)
        endif ()

        # GLAD

        # set GLAD path and define according to OpenGL version
        if (OPENGL_3_3_CORE)
            target_compile_definitions(umfeld-lib-interface INTERFACE OPENGL_3_3_CORE)
            target_compile_definitions(umfeld-lib PUBLIC OPENGL_3_3_CORE)
            set(GLAD_DIR "${UMFELD_GLAD_BASE_DIR}/glad_opengl_33")
            message(STATUS "OPEN_GL(GLAD) : OPENGL_3_3_CORE")
        elseif (OPENGL_2_0)
            target_compile_definitions(umfeld-lib-interface INTERFACE OPENGL_2_0)
            target_compile_definitions(umfeld-lib PUBLIC OPENGL_2_0)
            set(GLAD_DIR "${UMFELD_GLAD_BASE_DIR}/glad_opengl_20")
            message(STATUS "OPEN_GL(GLAD) : OPENGL_2_0")
        elseif (OPENGL_ES_3_0)
            target_compile_definitions(umfeld-lib-interface INTERFACE OPENGL_ES_3_0)
            target_compile_definitions(umfeld-lib PUBLIC OPENGL_ES_3_0)
            set(GLAD_DIR "${UMFELD_GLAD_BASE_DIR}/glad_opengles_30")
            message(STATUS "OPEN_GL       : OPENGL_ES_3_0")
            message(STATUS "OPEN_GL(GLAD) : OPENGL_ES_3_0")
        elseif (OPENGL_ES_2_0)
            target_compile_definitions(umfeld-lib-interface INTERFACE OPENGL_ES_2_0)
            target_compile_definitions(umfeld-lib PUBLIC OPENGL_ES_2_0)
            # ES2: reuse the ES 3.0 GLAD loader (gladLoadGLES2 works for ES 2.0 as well)
            set(GLAD_DIR "${UMFELD_GLAD_BASE_DIR}/glad_opengles_30")
            message(STATUS "OPEN_GL       : OPENGL_ES_2_0")
            message(STATUS "OPEN_GL(GLAD) : OPENGL_ES_2_0")
        endif ()

        # add GLAD as library (skip on Emscripten — GL functions are provided natively)
        if (NOT EMSCRIPTEN)
            file(GLOB GLAD_SRC "${GLAD_DIR}/../*.c")
            add_library(glad STATIC ${GLAD_SRC})
            if (OPENGL_3_3_CORE)
                target_compile_definitions(glad PRIVATE OPENGL_3_3_CORE)
            elseif (OPENGL_2_0)
                target_compile_definitions(glad PRIVATE OPENGL_2_0)
            elseif (OPENGL_ES_3_0)
                target_compile_definitions(glad PRIVATE OPENGL_ES_3_0)
            elseif (OPENGL_ES_2_0)
                target_compile_definitions(glad PRIVATE OPENGL_ES_2_0)
            else ()
                message(WARNING "OPENGL_VERSION not defined. for GLAD to work it must be either OPENGL_2_0, OPENGL_ES_2_0, OPENGL_ES_3_0 or OPENGL_3_3_CORE.")
            endif ()
            target_include_directories(glad
                    PUBLIC
                    $<BUILD_INTERFACE:${GLAD_DIR}/include>
                    $<INSTALL_INTERFACE:include>
            )
            target_link_libraries(umfeld-lib PRIVATE glad)
            target_link_libraries(umfeld-lib-interface INTERFACE glad)
        endif (NOT EMSCRIPTEN)
    endif (NOT DISABLE_OPENGL)
endif (NOT DISABLE_GRAPHICS)

##########################################################################################################
### SUPPRESS WARNINGS FOR APPLE                                                                         ###
##########################################################################################################

if (APPLE)
    set(CMAKE_SUPPRESS_DEVELOPER_WARNINGS ON)
endif (APPLE)

##########################################################################################################
### FIND PACKAGES + LIBRARIES                                                                          ###
##########################################################################################################

# LIBRARY OPTIONS SUMMARY:
#
#    | LIBRARY NAME       | OPTION           |
#    | ------------------ | ---------------- |
#    | SDL3               | DISABLE_SDL3     |
#    | curl               | DISABLE_CURL     |
#    | glm                | DISABLE_GRAPHICS |
#    | freetype           | DISABLE_FONT     |
#    | harfbuzz           | DISABLE_FONT     |
#    | OpenGL             | DISABLE_OPENGL   |
#    | portaudio          | ENABLE_PORTAUDIO |
#    | cairo              | DISABLE_PDF      |
#    | curses             | DISABLE_NCURSES  |
#    | ffmpeg             | DISABLE_VIDEO    |
#    | portmidi(vendored) | DISABLE_MIDI     |
#    | tracy              | ENABLE_PROFILING |

# SYSTEM

message(STATUS "START FINDING PACKAGES ...")

# @REMOVE -->
if (NOT EMSCRIPTEN)
    find_package(PkgConfig REQUIRED) # TODO check if this is redundant and now handled in `discover_library`
endif ()
# <-- @REMOVE
if (EMSCRIPTEN)
    # Emscripten: SDL3 is provided via port, no system libraries needed
    message(STATUS "    EMSCRIPTEN: using SDL3 port (-sUSE_SDL=3)")
    target_compile_options(umfeld-lib PUBLIC -sUSE_SDL=3 -Wno-experimental)
    target_link_options(umfeld-lib PUBLIC -sUSE_SDL=3 -Wno-experimental)
    target_compile_options(umfeld-lib-interface INTERFACE -sUSE_SDL=3 -Wno-experimental)
    target_link_options(umfeld-lib-interface INTERFACE -sUSE_SDL=3 -Wno-experimental)
    if (NOT DISABLE_FONT)
        message(STATUS "    EMSCRIPTEN: using freetype port (-sUSE_FREETYPE=1)")
        message(STATUS "    EMSCRIPTEN: using harfbuzz port (-sUSE_HARFBUZZ=1)")
        target_compile_options(umfeld-lib PUBLIC -sUSE_FREETYPE=1 -sUSE_HARFBUZZ=1)
        target_link_options(umfeld-lib PUBLIC -sUSE_FREETYPE=1 -sUSE_HARFBUZZ=1)
        target_compile_options(umfeld-lib-interface INTERFACE -sUSE_FREETYPE=1 -sUSE_HARFBUZZ=1)
        target_link_options(umfeld-lib-interface INTERFACE -sUSE_FREETYPE=1 -sUSE_HARFBUZZ=1)
    endif ()
elseif (WIN32)
    target_link_libraries(umfeld-lib PUBLIC wsock32 ws2_32 winmm)
elseif (APPLE)
    set(CMAKE_SUPPRESS_DEVELOPER_WARNINGS OFF)
elseif (UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(umfeld-lib PUBLIC Threads::Threads)
endif ()

if (NOT DISABLE_SDL3 AND NOT EMSCRIPTEN)
    discover_library(       # TODO maybe we need to handle SDL3 differently
            umfeld-lib
            SDL3            # find_package name
            SDL3::SDL3      # modern target name
            sdl3            # pkg-config name
            SDL3            # variable prefix
            "SDL3"          # manual lib names
            "SDL3/SDL.h"    # manual header
            PRIVATE         # link scope
    )
    #    if (NOT DISABLE_FONT)
    #        discover_library(
    #                umfeld-lib
    #                SDL3_ttf             # find_package name
    #                SDL3_ttf::SDL3_ttf   # modern target name
    #                sdl3-ttf             # pkg-config name
    #                SDL3_TTF             # variable prefix
    #                "SDL3_ttf"           # manual lib names
    #                "SDL3_ttf/SDL_ttf.h" # manual header
    #                PRIVATE              # link scope
    #        )
    #    endif (NOT DISABLE_FONT)
endif (NOT DISABLE_SDL3 AND NOT EMSCRIPTEN)

if (NOT DISABLE_CURL)
    discover_library(
            umfeld-lib
            CURL
            CURL::libcurl
            libcurl
            CURL
            "curl"
            "curl/curl.h"
            PRIVATE
    )
endif (NOT DISABLE_CURL)

# GRAPHICS + FONT + OPENGL

if (NOT DISABLE_GLM)
    # NOTE use vendored GLM as header-only library
    #      Prevent any find_package(glm) from picking up the Homebrew install by
    #      locking glm_DIR / glm_ROOT to the vendored copy before add_subdirectory.
    set(glm_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/glm" CACHE PATH "Force vendored GLM" FORCE)
    set(glm_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/external/glm" CACHE PATH "Force vendored GLM" FORCE)
    list(PREPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/glm")

    set(GLM_BUILD_LIBRARY OFF CACHE BOOL "" FORCE)
    set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLM_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
    set(GLM_QUIET ON CACHE BOOL "" FORCE)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/external/glm" ${CMAKE_BINARY_DIR}/glm)
    target_link_libraries(umfeld-lib PUBLIC glm::glm-header-only)
    target_link_libraries(umfeld-lib-interface INTERFACE glm::glm-header-only)
    # NOTE explicitly prepend the vendored GLM include path so it wins over any
    #      homebrew /opt/homebrew/include that later libraries add as a side-effect.
    target_include_directories(umfeld-lib BEFORE PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/external/glm>
            $<INSTALL_INTERFACE:include>
    )
    target_include_directories(umfeld-lib-interface BEFORE INTERFACE
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/external/glm>
            $<INSTALL_INTERFACE:include>
    )
    target_compile_definitions(umfeld-lib-interface INTERFACE GLM_ENABLE_EXPERIMENTAL)
    target_compile_definitions(umfeld-lib PUBLIC GLM_ENABLE_EXPERIMENTAL)
    message(STATUS "    PACKAGE: glm               ✓ using vendored library ( header-only )")
endif (NOT DISABLE_GLM)

if (NOT DISABLE_GRAPHICS)
    if (NOT DISABLE_FONT AND NOT EMSCRIPTEN)
        discover_library(       # TODO does freetype require OpenGL
                umfeld-lib
                Freetype
                Freetype::Freetype
                freetype2
                FREETYPE
                "freetype"
                "ft2build.h"
                PUBLIC           # TODO check if it causes problems with Homebrew to set this to PUBLIC ( it is required by HarfBuzz ).
        )
        discover_library(
                umfeld-lib
                HarfBuzz
                harfbuzz::harfbuzz
                harfbuzz
                HARFBUZZ
                "harfbuzz"
                "harfbuzz/hb.h"
                PRIVATE
        )
    endif (NOT DISABLE_FONT AND NOT EMSCRIPTEN)

    if (NOT DISABLE_OPENGL AND NOT EMSCRIPTEN)
        discover_library(
                umfeld-lib
                OpenGL
                OpenGL::GL
                gl
                OPENGL
                "GL"
                "GL/gl.h"
                PRIVATE
        )
    endif (NOT DISABLE_OPENGL AND NOT EMSCRIPTEN)
endif (NOT DISABLE_GRAPHICS)

# AUDIO

if (NOT DISABLE_AUDIO)
    if (ENABLE_PORTAUDIO)
        discover_library(
                umfeld-lib
                PortAudio
                PortAudio::PortAudio
                portaudio-2.0
                PORTAUDIO
                "portaudio"
                "portaudio.h"
                PRIVATE
        )
    endif (ENABLE_PORTAUDIO)
endif (NOT DISABLE_AUDIO)

# PDF

if (NOT DISABLE_PDF)
    discover_library(
            umfeld-lib
            Cairo
            Cairo::Cairo
            cairo
            CAIRO
            "cairo"
            "cairo/cairo-pdf.h"
            PRIVATE
    )
endif (NOT DISABLE_PDF)

# NCURSES

if (NOT DISABLE_NCURSES)
    if (WIN32)
        discover_library(
                umfeld-lib
                Curses
                Curses::Curses
                pdcurses
                PDCURSES
                "pdcurses"
                "curses.h"
                PRIVATE
        )
    else ()
        discover_library(
                umfeld-lib
                Curses
                Curses::Curses
                ncurses
                NCURSES
                "ncurses"
                "curses.h"
                PRIVATE
        )
    endif ()
endif (NOT DISABLE_NCURSES)

# FFMPEG

if (NOT DISABLE_VIDEO)
    # NOTE FFMPEG needs to be handled manually because of its multiple libraries
    pkg_check_modules(FFMPEG REQUIRED
            libavcodec
            libavformat
            libavutil
            libswscale
            libswresample
            libavdevice
    )
    target_link_directories(umfeld-lib PRIVATE ${FFMPEG_LIBRARY_DIRS})
    target_include_directories(umfeld-lib PRIVATE ${FFMPEG_INCLUDE_DIRS})
    target_link_libraries(umfeld-lib PRIVATE ${FFMPEG_LIBRARIES})
    if (APPLE)
        target_link_libraries(umfeld-lib PRIVATE
                "-framework AVFoundation"
                "-framework Foundation"
                "-framework CoreMedia"
        )
    endif ()
endif (NOT DISABLE_VIDEO)

# MIDI

if (NOT DISABLE_MIDI)
    if (DEFINED BUILD_SHARED_LIBS)
        set(_shared_libs_saved ${BUILD_SHARED_LIBS})
    endif ()

    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(BUILD_PORTMIDI_TESTS OFF CACHE BOOL "" FORCE)
    set(BUILD_JAVA_NATIVE_INTERFACE OFF CACHE BOOL "" FORCE)
    set(BUILD_DOC OFF CACHE BOOL "" FORCE)

    add_subdirectory(external/portmidi EXCLUDE_FROM_ALL)
    target_link_libraries(umfeld-lib PUBLIC portmidi)

    if (DEFINED _shared_libs_saved)
        set(BUILD_SHARED_LIBS ${_shared_libs_saved} CACHE BOOL "" FORCE)
    else ()
        unset(BUILD_SHARED_LIBS CACHE)
    endif ()
endif (NOT DISABLE_MIDI)

# @optional add libraries to interface target as well
#target_link_libraries(umfeld-lib-interface INTERFACE Freetype::Freetype HarfBuzz::harfbuzz)

##########################################################################################################
### PROFILING                                                                                          ###
##########################################################################################################

if (ENABLE_PROFILING)
    define_option_macro(ENABLE_PROFILING "ENABLING      : profiling ( with Tracy Profiler )")

    find_package(TRACY CONFIG REQUIRED)
    if (TRACY_FOUND)
        message(STATUS "              : found tracy library at ${TRACY_DIR}")
        target_link_libraries(umfeld-lib PUBLIC Tracy::TracyClient)
        target_compile_definitions(umfeld-lib PUBLIC ENABLE_TRACY)
        target_compile_definitions(umfeld-lib PUBLIC TRACY_ENABLE) # Enable Tracy zones
        if (APPLE)
            target_compile_definitions(umfeld-lib PUBLIC TRACY_DELAYED_INIT)
            target_compile_definitions(umfeld-lib PUBLIC TRACY_MANUAL_LIFETIME)
        endif (APPLE)
        target_link_libraries(umfeld-lib-interface INTERFACE Tracy::TracyClient)
        target_compile_definitions(umfeld-lib-interface INTERFACE ENABLE_TRACY)
        target_compile_definitions(umfeld-lib-interface INTERFACE TRACY_ENABLE) # Enable Tracy zones
        if (APPLE)
            target_compile_definitions(umfeld-lib-interface INTERFACE TRACY_DELAYED_INIT)
            target_compile_definitions(umfeld-lib-interface INTERFACE TRACY_MANUAL_LIFETIME)
        endif (APPLE)
    else ()
        message(STATUS "              : tracy not found")
    endif ()

    # TODO look into why `discover_library` does not work with Tracy
    #    discover_library(
    #            umfeld-lib
    #            TRACY
    #            tracy::tracy
    #            tracy
    #            TRACY
    #            "tracy"
    #            "tracy.h"
    #            PRIVATE
    #    )
endif (ENABLE_PROFILING)

message(STATUS "... DONE")

##########################################################################################################
### ENTRY POINT FOR APPLICATIONS SCRIPT                                                                ###
##########################################################################################################

function(add_umfeld_libs)
    if (NOT TARGET umfeld-lib-interface)
        message(FATAL_ERROR "umfeld-lib-interface target not found. Make sure to include Umfeld with `add_subdirectory(UMFELD_PATH...` before calling `add_umfeld_libs()`.")
    endif ()
    if (NOT TARGET umfeld-lib)
        message(FATAL_ERROR "umfeld-lib target not found. Make sure to include Umfeld with `add_subdirectory(UMFELD_PATH...` before calling `add_umfeld_libs()`.")
    endif ()

    target_link_libraries(${PROJECT_NAME} PRIVATE umfeld-lib-interface)
    target_link_libraries(${PROJECT_NAME} PRIVATE umfeld-lib)

    # @REMOVE -->
    # Add library + include search paths for macOS package managers
    if (APPLE)
        if (HOMEBREW_LIB_PATH)
            target_link_directories(${PROJECT_NAME} PRIVATE ${HOMEBREW_LIB_PATH})
        endif ()
        if (HOMEBREW_INCLUDE_PATH)
            target_include_directories(${PROJECT_NAME} PRIVATE ${HOMEBREW_INCLUDE_PATH})
        endif ()
        if (MACPORTS_LIB_PATH)
            target_link_directories(${PROJECT_NAME} PRIVATE ${MACPORTS_LIB_PATH})
        endif ()
        if (MACPORTS_INCLUDE_PATH)
            target_include_directories(${PROJECT_NAME} PRIVATE ${MACPORTS_INCLUDE_PATH})
        endif ()
    endif ()
    # <-- @REMOVE

    # ANGLE dylibs are copied next to the executable; add @executable_path so they are found at runtime
    if (ENABLE_ANGLE AND APPLE)
        set_target_properties(${PROJECT_NAME} PROPERTIES
                BUILD_RPATH "@executable_path"
                INSTALL_RPATH "@executable_path"
        )
    endif ()

    # Emscripten: add WebGL2 + WASM link flags and generate HTML output
    if (EMSCRIPTEN)
        target_link_options(${PROJECT_NAME} PRIVATE
                -sUSE_SDL=3
                -sUSE_WEBGL2=1
                -sFULL_ES3=1
                -sWASM=1
                -sALLOW_MEMORY_GROWTH=1
                -sMIN_WEBGL_VERSION=2
                -sMAX_WEBGL_VERSION=2
                -sASYNCIFY
        )
        if (NOT DISABLE_FONT)
            target_link_options(${PROJECT_NAME} PRIVATE -sUSE_FREETYPE=1 -sUSE_HARFBUZZ=1)
        endif ()
        # Generate .html output
        set_target_properties(${PROJECT_NAME} PROPERTIES SUFFIX ".html")
        # Use local shell.html if it exists in the application source directory
        get_target_property(_src_dir ${PROJECT_NAME} SOURCE_DIR)
        if (EXISTS "${_src_dir}/shell.html")
            target_link_options(${PROJECT_NAME} PRIVATE "--shell-file=${_src_dir}/shell.html")
            message(STATUS "EMSCRIPTEN    : using custom shell.html from ${_src_dir}")
        endif ()
        # Embed data/ folder if it exists
        if (EXISTS "${_src_dir}/data")
            target_link_options(${PROJECT_NAME} PRIVATE "--preload-file=${_src_dir}/data@/data")
        endif ()
    endif ()

    _umfeld_setup_target(${PROJECT_NAME})
endfunction()

##########################################################################################################
### TEST                                                                                               ###
##########################################################################################################

# run test from CLI with `cmake -B build -DBUILD_TESTING=ON ; cmake --build build ; ctest --test-dir build`

option(BUILD_TESTING "Enable tests" OFF)

if (BUILD_TESTING)
    message(STATUS "TESTING       : enabled")

    enable_testing()

    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "Build architectures for Mac OS X")

    target_compile_definitions(umfeld-lib PRIVATE UMFELD_TESTING)

    add_subdirectory(tests)
endif ()

##########################################################################################################
### ANGLE                                                                                              ###
##########################################################################################################

if (NOT DISABLE_OPENGL)
    if (APPLE AND UMFELD_OPENGL_VERSION STREQUAL "OPENGL_ES_3_0" AND NOT ENABLE_ANGLE)
        message(WARNING "OpenGL ES 3.0 on macOS requires ANGLE. setting `ENABLE_ANGLE` to `ON`")
        set(ENABLE_ANGLE ON)
    endif ()
    if (APPLE AND UMFELD_OPENGL_VERSION STREQUAL "OPENGL_ES_2_0" AND NOT ENABLE_ANGLE)
        message(WARNING "OpenGL ES 2.0 on macOS requires ANGLE. setting `ENABLE_ANGLE` to `ON`")
        set(ENABLE_ANGLE ON)
    endif ()

    if (ENABLE_ANGLE)
        if (APPLE)
            # TODO maybe move this into library folder(s)?
            set(UMFELD_ANGLE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/angle" CACHE STRING "ANGLE directory")
            message(STATUS "ANGLE_SUPPORT : ENABLED")
            message(STATUS "ANGLE_DIR     : ${UMFELD_ANGLE_DIR}")

            add_custom_command(TARGET umfeld-lib POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    ${UMFELD_ANGLE_DIR}/libEGL.dylib
                    ${UMFELD_ANGLE_DIR}/libGLESv2.dylib
                    # NOTE this relies on the build output of `umfeld-lib` being placed inside a subfolder
                    #      like `${CMAKE_BINARY_DIR}/umfeld-lib-umfeld-lib` so that copying ../ lands in app dir
                    $<TARGET_FILE_DIR:umfeld-lib>/..
            )
        else ()
            message(STATUS "ANGLE_SUPPORT : DISABLED ( not supported on this platform )")
        endif (APPLE)
    endif (ENABLE_ANGLE)
endif (NOT DISABLE_OPENGL)

##########################################################################################################
### HOMEBREW                                                                                           ###
##########################################################################################################

if (TARGET umfeld-lib AND NOT TARGET Umfeld::umfeld-lib)
    add_library(Umfeld::umfeld-lib ALIAS umfeld-lib)
endif ()
if (TARGET umfeld-lib-interface AND NOT TARGET Umfeld::umfeld-lib-interface)
    add_library(Umfeld::umfeld-lib-interface ALIAS umfeld-lib-interface)
endif ()

# --- INSTALL + CMake package export ---
include(CMakePackageConfigHelpers)

# 1) public headers
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/" DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
if (NOT DISABLE_OPENGL)
    if (DEFINED GLAD_DIR AND GLAD_DIR)
        install(DIRECTORY "${GLAD_DIR}/include/" DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    endif ()
endif (NOT DISABLE_OPENGL)
if (NOT DISABLE_GLM)
    # GLM_BUILD_INSTALL is OFF (we manage our own install), so we must
    # copy the vendored GLM headers manually into the install prefix.
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/external/glm/glm"
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
            PATTERN "CMakeLists.txt" EXCLUDE)
endif ()

# 2) libs
if (NOT DISABLE_OPENGL AND NOT EMSCRIPTEN)
    set(_UMFELD_INSTALL_TARGETS umfeld-lib umfeld-lib-interface glad)
else ()
    set(_UMFELD_INSTALL_TARGETS umfeld-lib umfeld-lib-interface)
endif ()

if (NOT DISABLE_GLM)
    list(APPEND _UMFELD_INSTALL_TARGETS glm-header-only)
endif ()

install(TARGETS
        ${_UMFELD_INSTALL_TARGETS}
        EXPORT UmfeldTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# 3) package config files
set(UMFELD_INSTALL_CMAKEDIR ${CMAKE_INSTALL_LIBDIR}/cmake/Umfeld)

write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/UmfeldConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
)

# optional helper module to kept 'add_umfeld_libs()' for consumers
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/cmake/UmfeldHelpers.cmake
        DESTINATION ${UMFELD_INSTALL_CMAKEDIR})

# export the targets for installed package
install(EXPORT UmfeldTargets
        NAMESPACE Umfeld::
        FILE UmfeldTargets.cmake
        DESTINATION ${UMFELD_INSTALL_CMAKEDIR}
)

# generate the installed package config with proper dependency handling
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/UmfeldConfig.cmake" [=[
# UmfeldConfig.cmake — works for both system and local (prefix) installs
#
# System install  : umfeld.pc is already on the global pkg-config path
# Local install   : we detect the co-located lib/pkgconfig and prepend it

if(NOT TARGET Umfeld::umfeld-lib)
    find_package(PkgConfig REQUIRED)

    # Resolve the install prefix from this file's location
    #   <prefix>/lib/cmake/Umfeld/UmfeldConfig.cmake  →  <prefix>
    get_filename_component(_UMFELD_PREFIX "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)

    # If a local umfeld.pc exists next to us, make pkg-config see it
    if(EXISTS "${_UMFELD_PREFIX}/lib/pkgconfig/umfeld.pc")
        set(ENV{PKG_CONFIG_PATH} "${_UMFELD_PREFIX}/lib/pkgconfig:$ENV{PKG_CONFIG_PATH}")
    endif()

    pkg_check_modules(UMFELD REQUIRED IMPORTED_TARGET umfeld)

    # Create convenient alias targets
    add_library(Umfeld::umfeld-lib INTERFACE IMPORTED)
    set_target_properties(Umfeld::umfeld-lib PROPERTIES
        INTERFACE_LINK_LIBRARIES PkgConfig::UMFELD
        INTERFACE_COMPILE_DEFINITIONS "GLM_ENABLE_EXPERIMENTAL"
    )

    add_library(Umfeld::umfeld-lib-interface INTERFACE IMPORTED)
    set_target_properties(Umfeld::umfeld-lib-interface PROPERTIES
        INTERFACE_LINK_LIBRARIES PkgConfig::UMFELD
        INTERFACE_COMPILE_DEFINITIONS "GLM_ENABLE_EXPERIMENTAL"
    )

    unset(_UMFELD_PREFIX)
endif()

if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/UmfeldHelpers.cmake")
    include("${CMAKE_CURRENT_LIST_DIR}/UmfeldHelpers.cmake")
endif()
]=])

install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/UmfeldConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/UmfeldConfigVersion.cmake"
        DESTINATION ${UMFELD_INSTALL_CMAKEDIR})

# 4) pkg-config - Define library list ONCE
set(UMFELD_PKGCONFIG_LIBS "-lumfeld-lib -lglad")
set(UMFELD_PKGCONFIG_REQUIRES "sdl3 freetype2 harfbuzz cairo libcurl")
set(UMFELD_PKGCONFIG_REQUIRES_PRIVATE "libavcodec libavformat libavutil libswresample libswscale libavdevice portaudio-2.0")
set(_LIBS_PRIVATE_LIST "${UMFELD_PKGCONFIG_LIBS}")

if (APPLE)
    list(APPEND _LIBS_PRIVATE_LIST
            "-framework OpenGL"
            "-framework Cocoa"
            "-framework IOKit"
            "-framework CoreVideo"
            "-framework CoreFoundation"
            "-framework CoreAudio"
            "-framework AudioToolbox"
            "-framework AVFoundation"
            "-framework CoreMedia"
            "-framework VideoToolbox")
else ()
    list(APPEND _LIBS_PRIVATE_LIST "-lGL")
endif ()

# Convert list to space-separated string for configure_file
string(REPLACE ";" " " UMFELD_PKGCONFIG_LIBS_PRIVATE "${_LIBS_PRIVATE_LIST}")

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/packaging/umfeld.pc.in
        ${CMAKE_CURRENT_BINARY_DIR}/umfeld.pc @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/umfeld.pc
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)

##########################################################################################################
### END OF SCRIPT                                                                                      ###
##########################################################################################################
