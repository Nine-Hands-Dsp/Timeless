#!/bin/bash
# Timeless (NINE HANDS | DSP) - compilation locale macOS (binaire universel)
# Prerequis : Xcode (outils en ligne de commande), CMake 3.22+.
# Usage : ./build_macos.sh          -> dist/Timeless.vst3
#         ./build_macos.sh install  -> copie aussi dans ~/Library/Audio/Plug-Ins/VST3
set -e
cd "$(dirname "$0")"
rm -rf build/_deps/juce-subbuild
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
rm -rf dist && mkdir -p dist
B=$(ls -d build/Timeless_artefacts/Release/VST3/Timeless.vst3 build/Timeless_artefacts/VST3/Timeless.vst3 2>/dev/null | head -1)
ditto "$B" dist/Timeless.vst3
codesign --force --deep --sign - dist/Timeless.vst3
echo "Plugin compile : $(pwd)/dist/Timeless.vst3"
if [ "$1" = "install" ]; then
  mkdir -p ~/Library/Audio/Plug-Ins/VST3
  rm -rf ~/Library/Audio/Plug-Ins/VST3/Timeless.vst3
  ditto dist/Timeless.vst3 ~/Library/Audio/Plug-Ins/VST3/Timeless.vst3
  echo "Installe dans ~/Library/Audio/Plug-Ins/VST3"
fi
