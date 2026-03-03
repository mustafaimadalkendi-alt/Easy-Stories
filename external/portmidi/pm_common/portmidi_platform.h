#ifndef PORTMIDI_PORTMIDI_PLATFORM_H
#define PORTMIDI_PORTMIDI_PLATFORM_H

// provide defines for platform

#if defined(__linux__) || defined(__linux) || defined(__gnu_linux__)
#define PM_PLATFORM_LINUX
#endif

#if defined(__APPLE__) && defined(__MACH__)
#define PM_PLATFORM_MACOS
#endif

#if defined(_WIN32)
#define PM_PLATFORM_WINDOWS
#endif

#if defined(__OpenBSD__) || defined(__FreeBSD__) || defined(__NetBSD__)
#define PM_PLATFORM_BSD
#endif

#if !defined(PM_PLATFORM_LINUX) && !defined(PM_PLATFORM_MACOS) && \
    !defined(PM_PLATFORM_WINDOWS) && !defined(PM_PLATFORM_BSD)
#warning "unknown platform — PortMidi may not work correctly"
#endif

// ignored for now:
// defined(PM_PLATFORM_HAIKU)
// defined(PM_PLATFORM_JAVA)

#endif /* PORTMIDI_PORTMIDI_PLATFORM_H */

// #include "portmidi_platform.h"
// #if defined(PM_PLATFORM_LINUX)
// #endif // PM_PLATFORM_LINUX
// 
// #include "portmidi_platform.h"
// #if defined(PM_PLATFORM_MACOS)
// #endif // PM_PLATFORM_MACOS
// 
// #include "portmidi_platform.h"
// #if defined(PM_PLATFORM_WINDOWS)
// #endif // PM_PLATFORM_WINDOWS
//
// #include "portmidi_platform.h"
// #if defined(PM_PLATFORM_HAIKU)
// #endif // PM_PLATFORM_HAIKU

