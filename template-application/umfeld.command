#!/bin/bash

UMFELD_APP_NAME="template" # <- change the application name here

# internal variables

UMFELD_CMD_SCRIPT_PATH=$(cd "$(dirname "${0}")" && pwd)
UMFELD_CMD_SCRIPT_NAME=$(basename "${0}")
UMFELD_APP_DIR="$UMFELD_CMD_SCRIPT_PATH"

# --- Shell Detection ---
case "$SHELL" in
    */zsh)  SHELL_INIT_FILE="$HOME/.zshrc" ;;
    */bash) SHELL_INIT_FILE="$HOME/.bashrc" ;;
    *)      SHELL_INIT_FILE="$HOME/.profile" ;;
esac

# --- RPI Detection ---
is_raspberry_pi() {
  # Handle various places the model string may exist
  if grep -qi raspberry /proc/device-tree/model 2>/dev/null; then
    return 0
  fi
  if grep -qi raspberry /sys/firmware/devicetree/base/model 2>/dev/null; then
    return 0
  fi
  return 1
}

if is_raspberry_pi; then
  TOTAL_CORES=$(nproc)
  SAFE_PARALLEL=$((TOTAL_CORES > 1 ? TOTAL_CORES - 1 : 1))
fi

cd "$UMFELD_CMD_SCRIPT_PATH" || exit 1

# --- Colors ---
RED___=$(tput setaf 1)
GREEN_=$(tput setaf 2)
YELLOW=$(tput setaf 3)
PURPLE=$(tput setaf 5)
GRAY__=$(tput setaf 8)
NO_COL=$(tput sgr0)

# --- TUI Helpers ---
tui_header() {
    clear
    echo -n "${GREEN_}"
    echo "=================================="
    echo "=== Umfeld Application Manager ==="
    echo "=================================="
    echo -n "${NO_COL}"
    echo
}

tui_prompt() {
    echo
    echo -n "${YELLOW}$1${NO_COL} "
    read -r input
    echo "$input"
}

tui_print_menu() {
    echo "  1) configure"
    echo "  2) compile"
    echo "  3) run"
    echo "  4) clean"
    echo "  5) exit"
    echo "  6) help"
    echo
    echo -n "${YELLOW}Choose an option (1–6): ${NO_COL}"
}

tui_help() {
    echo -n "${NO_COL}"
    echo "  welcome to Umfeld, an environment for audio- and graphics-based applications. this"
    echo "  script aims to simplify the development of Umfeld applications, at the same time it"
    echo "  also encourages you to NOT use it and try interacting with the command line interface"
    echo "  (CLI) instead ... afterall, WE ❤ CLI"
    echo -n "${NO_COL}"
    echo

    echo -n "${YELLOW}"
    echo "  ================================"
    echo "  === FOLDER STRUCTURE         ==="
    echo "  ================================"
    echo -n "${NO_COL}"
    echo
    echo "  the default folder structure of an Umfeld application looks like this:"
    echo
    echo "  ${PURPLE}."
    echo "  ├── ${GREEN_}application.cpp${PURPLE}         # your application source"
    echo "  ├── ${GREEN_}CMakeLists.txt${PURPLE}          # build configuration"
    echo "  ├── ${GREEN_}umfeld.command${PURPLE}          # this helper script"
    echo "  └── ${YELLOW}build-<name>/${PURPLE}           # build output (created after configure)"
    echo

    echo -n "${YELLOW}"
    echo "  ================================"
    echo "  === OPTIONS                  ==="
    echo "  ================================"
    echo -n "${NO_COL}"
    echo
    echo "  ${GREEN_}1) configure${NO_COL}"
    echo "     runs CMake to prepare the build system."
    echo "     creates the build-<name>/ directory."
    echo "     command:"
    echo         "${GRAY__}"
    echo "       cmake -B build-$UMFELD_APP_NAME"
    echo         "${NO_COL}"
    echo "  ${GREEN_}2) compile${NO_COL}"
    echo "     compiles your application using CMake."
    echo "     creates the executable in build-<name>/."
    echo "     command:"
    echo         "${GRAY__}"
    if is_raspberry_pi; then
      echo "       cmake --build build-$UMFELD_APP_NAME --parallel $SAFE_PARALLEL"
      echo         "${NO_COL}"
      echo -n "${RED___}"
      echo "     WARNING: You are building on an Raspberry Pi."
      echo "     using \"--parallel\" may crash the system."
      echo "     consider using \"--parallel $SAFE_PARALLEL\" for stability."
      echo -n "${NO_COL}"
      echo
    else
      echo "       cmake --build build-$UMFELD_APP_NAME --parallel"
      echo         "${NO_COL}"
    fi
    
    echo "  ${GREEN_}3) run${NO_COL}"
    echo "     launches your compiled application."
    echo "     command:"
    echo         "${GRAY__}"
    echo "       ./build-$UMFELD_APP_NAME/$UMFELD_APP_NAME"
    echo         "${NO_COL}"
    echo "  ${GREEN_}4) clean${NO_COL}"
    echo "     removes the build-<name>/ directory."
    echo "     command:"
    echo         "${GRAY__}"
    echo "       rm -rf build-$UMFELD_APP_NAME"
    echo         "${NO_COL}"
    echo "  ${GREEN_}5) exit${NO_COL}"
    echo "     exit this helper script."
    echo
    echo "  ${GREEN_}6) help${NO_COL}"
    echo "     show this help screen."
    echo

    echo -n "${YELLOW}"
    echo "  ================================"
    echo "  ===  ENVIRONMENT VARIABLE    ==="
    echo "  ================================"
    echo -n "${NO_COL}"
    echo
    echo "  - UMFELD_PATH :: path to the Umfeld library source"
    echo
    echo "  to make UMFELD_PATH persist in your shell run these commands:"
    echo      "${GRAY__}"
    echo "    echo 'export UMFELD_PATH=/path/to/umfeld' >> $SHELL_INIT_FILE"
    echo "    source $SHELL_INIT_FILE"
    echo      "${NO_COL}"
    echo "  for more info vist ${GREEN_}https://umfeld.org${NO_COL}"
    echo
    echo "  - UMFELD_APP_NAME :: name of the application. can be edited in this helper script at"
    echo "    top of this file: umfeld.command"
    echo

    echo
    echo -n "${YELLOW}press enter to continue...${NO_COL}"
    read -r _
}

# --- Check UMFELD_PATH ---
#
# RECOMMENDED: Set UMFELD_PATH persistently in your shell init file.
# Detected shell: $SHELL
#   echo 'export UMFELD_PATH=/path/to/umfeld' >> $SHELL_INIT_FILE
#   source $SHELL_INIT_FILE
#
if [ -z "$UMFELD_PATH" ]; then
    tui_header
    echo "${YELLOW}UMFELD_PATH not set.${NO_COL}"
    echo -n "${YELLOW}Enter path to Umfeld library: ${NO_COL}"
    read -r UMFELD_PATH
    export UMFELD_PATH
fi

# --- Check application.cpp ---
if [ ! -f "application.cpp" ]; then
    tui_header
    echo "${YELLOW}No application.cpp found. Creating default Umfeld app...${NO_COL}"
    sleep 2
    cat > application.cpp <<'EOL'
#include "Umfeld.h"

using namespace umfeld;

void settings() {
    size(1024, 768);
}

void setup() {
    colorMode(RGB, 1.0, 1.0, 1.0, 1.0);
    noFill();
    stroke(1.0f, 0.25f, 0.35f);
}

void draw() {
    background(0.85f);
    const float size = 50.0f;
    const float x    = width / 2.0f;
    const float y    = height / 2.0f;
    line(x - size, y - size, x + size, y + size);
    line(x - size, y + size, x + size, y - size);
}
EOL
fi

# --- Check CMakeLists.txt ---
if [ ! -f "CMakeLists.txt" ]; then
    tui_header
    echo "${YELLOW}No CMakeLists.txt found. Creating default...${NO_COL}"

    echo -n "${YELLOW}Enter application name: ${NO_COL}"
    read -r UMFELD_APP_NAME
    export UMFELD_APP_NAME

    echo "${YELLOW}Creating script for '$UMFELD_APP_NAME' application...${NO_COL}"
    sleep 2
    cat > CMakeLists.txt <<EOL
cmake_minimum_required(VERSION 3.12)

# set application name
project($UMFELD_APP_NAME)
# set path to Umfeld library 'UMFELD_PATH',
set(UMFELD_PATH "\$ENV{UMFELD_PATH}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# add sources

include_directories(".")
file(GLOB SOURCE_FILES "*.cpp")
add_executable(\${PROJECT_NAME} \${SOURCE_FILES})

# add umfeld

add_subdirectory(\${UMFELD_PATH} \${CMAKE_BINARY_DIR}/umfeld-lib-\${PROJECT_NAME})
add_umfeld_libs()
EOL
else
    # Extract the project name from the existing CMakeLists.txt
    UMFELD_APP_NAME=$(grep -m 1 "project(" CMakeLists.txt | sed -E "s/project\(([^)]+)\).*/\1/")
    export UMFELD_APP_NAME
    echo "${YELLOW}Found existing CMakeLists.txt. Using project name: '$UMFELD_APP_NAME'${NO_COL}"
fi

UMFELD_APP_BUILD_FOLDER="build-$UMFELD_APP_NAME"

# --- Main Menu ---
while true; do
    tui_header
    echo -n "${PURPLE}"
    echo "UMFELD_APP_NAME         : ${NO_COL}$UMFELD_APP_NAME"
    echo -n "${PURPLE}"
    echo "UMFELD_APP_DIR          : $UMFELD_APP_DIR"
    echo "UMFELD_APP_BUILD_FOLDER : $UMFELD_APP_BUILD_FOLDER"
    echo "UMFELD_PATH             : $UMFELD_PATH"
    echo "${NO_COL}"
    tui_print_menu
    read -r choice

    case $choice in
        1)
            clear
            tui_header
            echo "${GREEN_}Configure:${NO_COL}"
            cmake -B $UMFELD_APP_BUILD_FOLDER
            tui_prompt "press enter to continue..."
            ;;
        2)
            clear
            tui_header
            echo "${GREEN_}Compiling...${NO_COL}"
            if is_raspberry_pi; then
                cmake --build $UMFELD_APP_BUILD_FOLDER --parallel $SAFE_PARALLEL
            else
                cmake --build $UMFELD_APP_BUILD_FOLDER --parallel
            fi
            echo "  compiling project..."
            tui_prompt "press enter to continue..."
            ;;
        3)
            clear
            tui_header
            echo "${GREEN_}Running...${NO_COL}"
            ./$UMFELD_APP_BUILD_FOLDER/$UMFELD_APP_NAME
            echo "  running project..."
            tui_prompt "press enter to continue..."
            ;;
        4)
            clear
            tui_header
            echo "${GREEN_}Clean:${NO_COL}"
            rm -rf $UMFELD_APP_BUILD_FOLDER
            echo "  project cleaned..."
            sleep 1
            ;;
        5)
            exit 0
            ;;
        6)
            clear
            tui_header
            tui_help
            ;;
        *)
            echo "${RED___}invalid option. choose a number between 1 and 6.${NO_COL}"
            sleep 1
            ;;
    esac
done
