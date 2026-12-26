#!/bin/bash
# Builds Rack Eight on this Mac, tests it, and installs the app and both plugins for whoever runs it. Uses no GitHub
# minutes. Quit Rack Eight and your music program first. An older Rack Eight in the same places is replaced.
#   bash tools/build_on_mac.sh
set -euo pipefail
cd "$(dirname "$0")/.."

if ! xcode-select -p > /dev/null 2>&1; then
    echo "Apple's command line tools are missing. Run this, wait until it is done, then try again: xcode-select --install"
    exit 1
fi
cmake=$(command -v cmake || echo /Applications/CMake.app/Contents/bin/cmake)
if [ ! -x "$cmake" ]; then
    echo "CMake is missing. Get it from https://cmake.org/download, drag it into Applications, then try again."
    exit 1
fi

"$cmake" -S . -B build
"$cmake" --build build --parallel "$(sysctl -n hw.ncpu)"
"$(dirname "$cmake")/ctest" --test-dir build --output-on-failure -j4
echo "Computer load on this Mac, $(sysctl -n machdep.cpu.brand_string):"
./build/bench | tee build/load.txt

apps=/Applications
[ -w "$apps" ] || apps="$HOME/Applications"
install() {  # what, folder
    codesign --force --deep --sign - "build/RackEight_artefacts/Release/$1"
    mkdir -p "$2"
    rm -rf "${2:?}/$(basename "$1")"
    cp -R "build/RackEight_artefacts/Release/$1" "$2/"
    echo "Installed $2/$(basename "$1")"
}
install "Standalone/Rack Eight.app" "$apps"
install "AU/Rack Eight.component" "$HOME/Library/Audio/Plug-Ins/Components"
install "VST3/Rack Eight.vst3" "$HOME/Library/Audio/Plug-Ins/VST3"
