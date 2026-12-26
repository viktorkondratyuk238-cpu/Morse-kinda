#!/usr/bin/env bash
# Build and run the host unit tests (backend logic + UI/framebuffer/SSD1306).
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/host
CXXFLAGS="-std=c++17 -Wall -Wextra -Werror -O2 -I src"
g++ $CXXFLAGS src/backend/*.cpp test/test_backend.cpp -o build/host/test_backend
g++ $CXXFLAGS src/backend/*.cpp src/frontend/*.cpp src/drivers/ssd1306.cpp test/test_ui.cpp -o build/host/test_ui
./build/host/test_backend
echo
./build/host/test_ui
