cmake_minimum_required(VERSION 3.12)

# Test executable - only works when included from main umfeld CMakeLists.txt
if(NOT TARGET umfeld-lib-interface)
    message(FATAL_ERROR "Tests must be built as part of the main umfeld project")
endif()

add_executable(umfeld-tests
    tests_main.cpp
)

# Add umfeld include paths
target_include_directories(umfeld-tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/include/shaders
    ${CMAKE_SOURCE_DIR}/include/libraries
    ${CMAKE_SOURCE_DIR}/include/libraries/dr_libs
    ${CMAKE_SOURCE_DIR}/include/libraries/ip
    ${CMAKE_SOURCE_DIR}/include/libraries/libtess2
    ${CMAKE_SOURCE_DIR}/include/libraries/osc
    ${CMAKE_SOURCE_DIR}/include/libraries/pffft
)

# Link to umfeld library and SDL3
target_link_libraries(umfeld-tests PRIVATE
    umfeld-lib-interface
    umfeld-lib
    SDL3::SDL3
)

# Add FFmpeg library directories if available
if(DEFINED FFMPEG_LIBRARY_DIRS)
    target_link_directories(umfeld-tests PRIVATE ${FFMPEG_LIBRARY_DIRS})
endif()
if(DEFINED FFMPEG_LIBRARIES)
    target_link_libraries(umfeld-tests PRIVATE ${FFMPEG_LIBRARIES})
endif()

# Unit test definitions
target_compile_definitions(umfeld-tests PRIVATE
    UMFELD_DATA_PATH="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/"
)

# Register with CTest
add_test(NAME UmfeldTests COMMAND umfeld-tests)

# Custom test command for verbose output
add_custom_target(run-tests
    COMMAND umfeld-tests --verbose
    DEPENDS umfeld-tests
    COMMENT "Running Umfeld test suite..."
)
