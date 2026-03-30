#!/bin/bash

UMFELD_APP_NAME="template"
UMFELD_CMD_SCRIPT_PATH=$(cd "$(dirname "${0}")" && pwd)
UMFELD_CMD_SCRIPT_NAME=$(basename "${0}")
UMFELD_APP_DIR="$UMFELD_CMD_SCRIPT_PATH/$UMFELD_CMD_SCRIPT_NAME"
cd "$UMFELD_CMD_SCRIPT_PATH" || exit 1

#cd "$(dirname "$0")" || exit 1
#UMFELD_APP_DIR="$(dirname "$0")"

# --- Colors ---
RED=$(tput setaf 1)
GREEN=$(tput setaf 2)
YELLOW=$(tput setaf 3)
PURPLE=$(tput setaf 5)
NC=$(tput sgr0) # No Color

# --- TUI Helpers ---
tui_header() {
    clear
    echo -n "${GREEN}"
    echo "=================================="
    echo "=== Umfeld Application Manager ==="
    echo "=================================="
    echo -n "${NC}"
    echo
}

tui_prompt() {
    echo
    echo -n "${YELLOW}$1${NC} "
    read -r input
    echo "$input"
}

tui_print_menu() {
    echo "  1) configure"
    echo "  2) compile"
    echo "  3) run"
    echo "  4) clean"
    echo "  5) exit"
    echo
    echo -n "${YELLOW}Choose an option (1–5): ${NC}"
}

# --- Check UMFELD_PATH ---
if [ -z "$UMFELD_PATH" ]; then
    tui_header
    echo "${YELLOW}UMFELD_PATH not set.${NC}"
    echo -n "${YELLOW}Enter path to Umfeld library: ${NC}"
    read -r UMFELD_PATH
    export UMFELD_PATH
fi

# --- Check main.cpp ---
if [ ! -f "application.cpp" ]; then
    tui_header
    echo "${YELLOW}No main.cpp found. Creating default Umfeld app...${NC}"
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
    echo "${YELLOW}No CMakeLists.txt found. Creating default...${NC}"

    echo -n "${YELLOW}Enter application name: ${NC}"
    read -r UMFELD_APP_NAME
    export UMFELD_APP_NAME

    echo "${YELLOW}Creating script for '$UMFELD_APP_NAME' application...${NC}"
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
    echo "${YELLOW}Found existing CMakeLists.txt. Using project name: '$UMFELD_APP_NAME'${NC}"
fi

UMFELD_APP_BUILD_FOLDER="build-$UMFELD_APP_NAME"

# --- Main Menu ---
while true; do
    tui_header
    echo -n "${NC}"
    echo "UMFELD_APP_NAME         : $UMFELD_APP_NAME"
    echo -n "${PURPLE}"
    echo "UMFELD_APP_DIR          : $UMFELD_APP_DIR"
    echo "UMFELD_APP_BUILD_FOLDER : $UMFELD_APP_BUILD_FOLDER"
    echo "UMFELD_PATH             : $UMFELD_PATH"
    echo "${NC}"
    tui_print_menu
    read -r choice

    case $choice in
        1)
            tui_header
            echo "${GREEN}Configure:${NC}"
            cmake -B $UMFELD_APP_BUILD_FOLDER
            tui_prompt "Press Enter to continue..."
            ;;
        2)
            tui_header
            echo "${GREEN}Compiling...${NC}"
            cmake --build $UMFELD_APP_BUILD_FOLDER --parallel
            echo "  compiling project..."
            tui_prompt "Press Enter to continue..."
            ;;
        3)
            tui_header
            echo "${GREEN}Running...${NC}"
            ./$UMFELD_APP_BUILD_FOLDER/$UMFELD_APP_NAME
            echo "  running project..."
            tui_prompt "Press Enter to continue..."
            ;;
        4)
            tui_header
            echo "${GREEN}Clean:${NC}"
            rm -rf $UMFELD_APP_BUILD_FOLDER
            echo "  project cleaned..."
            sleep 1
            ;;
        5)
            exit 0
            ;;
        *)
            echo "${RED}Invalid option.${NC}"
            sleep 1
            ;;
    esac
done
