#!/usr/bin/env bash
# Render UI previews to build/preview/*.png for visual inspection on the host.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/preview
g++ -std=c++17 -Wall -Wextra -Werror -O2 -I src \
    src/backend/*.cpp src/frontend/*.cpp test/preview_ui.cpp -o build/host/preview_ui
./build/host/preview_ui
python3 test/ppm2png.py
