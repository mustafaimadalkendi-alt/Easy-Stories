cmake_minimum_required(VERSION 3.12)

project(template)                                 # set application name
set(UMFELD_PATH "$ENV{UMFELD_PATH}")              # use shell environment variable 'UMFELD_PATH',
set(UMFELD_PATH "/path/to/umfeld/library")        # use absolute path,
set(UMFELD_PATH "${CMAKE_CURRENT_SOURCE_DIR}/..") # or use relative path to set path to umfeld library

# --------- no need to change anything below this line ---------

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# add sources

include_directories(".")
file(GLOB SOURCE_FILES "*.cpp")
add_executable(${PROJECT_NAME} ${SOURCE_FILES})

# add umfeld
#set(UMFELD_OPENGL_VERSION "OPENGL_ES_3_0")       # set OpenGL version. currently available: "OPENGL_3_3_CORE" or "OPENGL_ES_3_0"
#option(ENABLE_ANGLE "Enable ANGLE OpenGL ES emulation on macOS ( apple silicon )" ON)
add_subdirectory(${UMFELD_PATH} ${CMAKE_BINARY_DIR}/umfeld-lib-${PROJECT_NAME})
add_umfeld_libs()
